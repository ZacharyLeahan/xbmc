# Original Xbox dashboard features

Redux is the reference for controller navigation and launch behavior. Omega served a remote Games search and sorted launch history using the Redux catalog and its own launch records. Earlier hardware tests covered FTP, launch and return to Redux. [Remote MCP results](OMEGA-PARITY.md#public-mcp-from-the-xbox) · [32X launch fix](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/8) · [Emulator tests](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/10) · [Redux reference revision](https://github.com/antonic901/xbmc4xbox-redux/tree/8d587df1f0df297c991e298893198197a4cf5c1e)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

**🟡 Partial · Repeated Games wall previews.** On Omega’s 966-entry wall, both the cover-only and preview runs returned to Home 30 times in 64 MiB xemu. In cycles 26–30 the preview arm had 772 KiB less free RAM at Home than the cover-only arm. Within the preview run the median fell 128 KiB from cycles 6–10 to cycles 26–30. Texture storage returned to the same Home baseline in both arms. A matched Redux run would be needed for a dashboard comparison. [64 MiB xemu preview results](tools/preview-memory/RESULTS.md)

🔍 **TV episode progress on Omega.** Movie playback evidence does not establish that two episodes retain independent bookmarks and watched flags. The [TV Shows acceptance test](OMEGA-PARITY.md#tv-shows-library) compares with Windows Omega first. A matched Redux run remains open.

Kodi can serve Chorus2 to an authorized phone away from home while Kodi is the running title. Launching another XBE ends that session. [Remote browser evidence](OMEGA-PARITY.md#chorus2-over-tailscale)

## December 11, 2026 tracker and hardware check

The [Xodi 5.0 tracker](https://github.com/antonic901/xbmc4xbox-redux/issues/224) still lists navigation sounds during music, soundtrack management, FTP replacement, branding and additional visualizations/screensavers. The Redux tracker also includes a [WolfSSL certificate-loading hang](https://github.com/antonic901/xbmc4xbox-redux/issues/258) and [contribution policy](https://github.com/antonic901/xbmc4xbox-redux/issues/255). For Omega, stalled artwork or a stalled catalog fetch is a relevant user-visible symptom. The Redux ticket identifies a specific DLL-loader path, so diagnosing the same cause here requires evidence from Omega.

On the physical Xbox, a PC on the LAN posted the phone dashboard's read-only `Xbox.Games` / `search_index` request to Kodi. The first request in this session took 2,370 ms for the full index. Five subsequent alternating pairs gave the following results, timed through receipt of the entire response body.

| Filter | Title suggestions | JSON bytes | Warm median | Warm range |
| --- | ---: | ---: | ---: | ---: |
| All platforms | 6,780 | 173,582 | 315 ms | 258–372 ms |
| Super Nintendo | 1,102 | 34,249 | 160 ms | 141–198 ms |

Browser parsing, painting and controller-to-screen latency need separate measurements. The first full-index request is a candidate for improving time to the first suggestion.

## December 12 parity review

For music, the closest outstanding Xodi comparison is navigation sounds during a playing album. Local and LAN album playback, track advance and navigation have hardware evidence. A matched audio recording while navigating is still needed to evaluate mixing. Soundtrack management and additional visualizations are separate open items in the [Xodi release tracker](https://github.com/antonic901/xbmc4xbox-redux/issues/224).

The fresh issue review also found [trainer heap release](https://github.com/antonic901/xbmc4xbox-redux/issues/229), [legacy system labels](https://github.com/antonic901/xbmc4xbox-redux/issues/268), [presence integration](https://github.com/antonic901/xbmc4xbox-redux/issues/267), [SQLite](https://github.com/antonic901/xbmc4xbox-redux/issues/233), [library build cleanup](https://github.com/antonic901/xbmc4xbox-redux/issues/269) and [formatting CI](https://github.com/antonic901/xbmc4xbox-redux/issues/228). The trainer ticket concerns Redux's trainer loader. Omega's open Games memory measurement concerns artwork and previews.

## What this fork adds beyond XBMC4Xbox Redux

[Physical Games wall measurements](tools/games-wall-timing/RESULTS.md) cover trigger release, visible artwork, delayed previews and the stock-memory xemu check.

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Import installed game metadata and audit its media | Redux’s XBMC4Gamers provider reads per-game XML. Omega checks whether installed artwork and clips decode, tries grouped versions and exports unresolved entries. An equivalent end-to-end Redux audit is 🔍 Unverified. [Redux provider](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/addons/metadata.programs.xbmc4gamers/default.py) · [Hardware audit](ES-DE-PARITY.md#repair-a-gameplay-preview) |
| **➕ Fork addition** | Import an existing Emustation game list | Redux already remembers the emulator selected for a ROM. Its automatic lookup checks four system and extension mappings. Omega additionally reads the executable and ROM pair from Emustation’s generated lists. The importer read lists from multiple systems. Two N64 scans resolved the same cartridges against standalone ROMs, and one sampled cartridge reached its title screen after a restart. [Launch rules and credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library) |
| **➕ Fork addition** | Resolve CoinOPS disc markers during indexing | For recognized cores, Omega can follow an empty menu ZIP to the sibling game folder and select a matching disc image or track sheet. One resolved disc reached the PC Engine CD BIOS. This extends the discovery logic in the reviewed Redux ROM launcher. [Redux ROM launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp) · [Omega indexer](tools/index-emulators.py) |

**🟡 Dashboard input recovery.** In xemu, XODK Omega continued answering FTP with both pads removed and recognized each pad on reconnection. The earlier retail exit tests cover FTP-client cleanup. Controller recovery on retail Redux and Omega still needs a matched test. [Controller evidence](KODI4XBOX-PARITY.md#open-issues-and-the-original-projects-stability-concerns)

| Status | Redux workflow | Where Omega stands | Remaining work |
| --- | --- | --- | --- |
| **🟡 Partial** | Stop one movie and immediately start another | Redux clears the renderer stop flag in `PreInit` so the next movie observes its presentation wait. That fix motivated Omega’s A → B → A test. Ten cycles passed in each of SD and 720p xemu. Earlier physical testing passed in SD. | A matched physical SD run with stock and patched XODK completed 30 stops per build. Both ended at 71,752 KiB free. The separate page-release probe demonstrated the SDK defect and verified the override. One 720p A → B → A sequence also passed on the physical Xbox. Repeated 720p transitions and longer Stop reliability remain open. [Matched hardware results](tools/xodk-hardware/RESULTS.md#repeated-movie-stops) The Redux source change provides no per-stop memory benchmark. [Redux fix](https://github.com/antonic901/xbmc4xbox-redux/commit/152a0df2eef30c6a2e5ccff5cee8b4a6adfe79cb) · [Omega measurements](KODI4XBOX-PARITY.md#movie-transitions-and-lan-playback) |
| **✅ Covered** | Audible feedback while navigating menus | Six controller moves produced six cursor sounds over HDMI on the retail Xbox. | The sound and action bindings come from [upstream Kodi Omega](OMEGA-PARITY.md#menu-navigation). |
| **✅ Covered** | Browse games by cover and launch with the controller | A retail Xbox opened All Games and the platform collections. Trigger scrolling was exercised in each collection. One native Xbox game launched from its cover. | The sweep sampled visible titles in each collection. Original covers, game screenshots and labeled homebrew cards are distinguished in the [artwork guide](GAMES-ARTWORK.md). |
| **✅ Covered** | See the current letter while scrolling alphabetically | Redux Estuary displays the selected item’s sort letter in its header. Omega uses that Kodi value in a badge on the right edge. The retail capture showed a digit followed by A, B and C, and the badge cleared between holds. [Redux skin control](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/addons/skin.estuary/xml/Includes.xml#L1079-L1092) | A matched Redux test of trigger speed and stopping distance remains open. [Omega measurements](OMEGA-PARITY.md#games-and-estuary) |
| **🟡 Partial** | Recent games, information and filters | Home shows mixed recently played titles. Games supports title, genre, publisher, developer, year, platform and launch-method filters, with counts and multiple selections. List views can show a synopsis and a gameplay preview when supplied. | Missing source metadata limits which titles can be found by a given field. Broad metadata coverage and filter responsiveness across library sizes remain to be measured. |
| **✅ Covered** | Discover newly copied games | Uploaded a native Xbox game via Omega FTP. Updating the library picked up the new installation. Searching by part of its title returned its cover and launched the game to its phone-pairing screen. | At 30 capture frames/s, reopening the Xbox collection took 2.77 s before and 2.90 s after the scan to settle all 15 visible covers, measured from the first visible transition. One matched reopening per condition. |
| **✅ Covered** | Transfer files while the dashboard is running | The opt-in FTP server passed physical upload, rename, active and passive transfer tests. A resumed download past the 2 GiB boundary worked. | See the separate exit test below. |
| **✅ Covered** | Exit to the dashboard with an FTP client connected | The physical Xbox returned to Redux and accepted a fresh FTP login 9.38 s after requesting Exit with an idle client and 8.64 s during a movie download. | Cam Link showed Redux Home and Omega relaunched after each run. One trial per client state. |
| **🟡 Partial** | Browse saves and use controller memory cards | Omega browses hard-drive saves under `E:\UDATA` and opens a save folder in File manager. Redux also detects insertion and removal of controller memory units. | Expose memory units as copy destinations and test insertion, copying and removal. |
| **🟡 Partial** | Choose a ROM and launch its emulator | One 32X fighting game reached a fight on a physical Xbox. One arcade tile exposed its CoinOPS and MAMEoXtras versions in a chooser. | One imported cartridge reached its cartridge intro. One resolved disc reached the PC Engine CD BIOS. Player-controlled gameplay remains unverified for those two titles. [Index and launcher setup](GAMES-ARTWORK.md) |
| **✅ Covered** | Remember the selected emulator | Redux saves an emulator for each ROM. Omega saved the Emustation version of a PC Engine cartridge and highlighted it after restarting. | Confirmed on a physical Xbox with two versions on one tile. |
| **⬜ Open** | Per-game region and trainer settings | Redux remembers launch options including forced video region and trainer choices. Omega currently launches the installed XBE. | Decide which options belong in the Games context menu. |
| **⬜ Open** | Cooling controls | Redux implements temperature-driven fan control and a manual override. | An equivalent Omega control has yet to be implemented and tested. |

For controller navigation and setup, see the [Xbox guide](README.md). The [Redux ROM launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp), [per-game launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/XBELauncher.cpp) and [Omega storage provider](port/xbmc/platform/xbox/storage/XboxStorageProvider.cpp) show the implementation boundaries.

Compare the original NXDK port’s [roadmap and open issues](KODI4XBOX-PARITY.md). For per-profile saves and game artwork compatibility, see [XBMC4Gamers parity](XBMC4GAMERS-PARITY.md).

### Drive information

✅ Verified on a 128 MiB physical Xbox with XODK. From Home, Settings → System information → Storage showed the installed SATA SSD model and firmware, 3726.0 GiB capacity, disabled password protection, an unlocked session, and free/total space for C, E and F. Summary agreed with Storage on the Games volume. This run exercised a drive with protection disabled. Protected drives and controllers that omit ATA identity data still need hardware coverage. [Implementation and credits](README.md#xbox-drive-information)
