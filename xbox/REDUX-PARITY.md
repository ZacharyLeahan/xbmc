# Original Xbox dashboard features

XBMC4Xbox Redux is the reference for using the console from the couch. This comparison covers the XODK build of Omega on the parity branch. A physical test used a separate application folder and a copy of the library. The existing dashboard remained the boot dashboard. [Redux source at the comparison revision](https://github.com/antonic901/xbmc4xbox-redux/tree/8d587df1f0df297c991e298893198197a4cf5c1e)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

| Status | Redux workflow | Where Omega stands | Remaining work |
| --- | --- | --- | --- |
| **✅ Covered** | Browse games by cover and launch with the controller | On a physical Xbox, Omega showed 1,225 entries, displayed installed covers and launched *50 Cent: Bulletproof*. Some test installations displayed placeholders. | Check scrolling across the entire installed collection in HD. |
| **🟡 Partial** | Recent games, information and filters | Omega reads a copied Redux catalog, keeps its own launch history, and offers genre, publisher, year and game-feature filters. Multiplayer filtering depends on metadata. | Check metadata coverage across a real collection. |
| **🟡 Partial** | Discover newly copied games | In xemu, adding an installation via FTP raised the catalog count from 981 to 982. Removing it restored 981. Local metadata can be rescanned from **Games → Update library**. | Repeat the copy, discovery and launch sequence on retail hardware. |
| **✅ Covered** | Transfer files while the dashboard is running | The opt-in FTP server passed physical upload, rename, active and passive transfer tests. A resumed download past the 2 GiB boundary worked. | See the separate exit test below. |
| **⛔ Blocked** | Exit to the dashboard with an FTP client connected | An earlier retail build stalled. The revised return path passed in xemu. | Verify a clean return on retail hardware with the client still connected. |
| **🟡 Partial** | Browse saves and use controller memory cards | Omega browses hard-drive saves under `E:\UDATA` and opens a save folder in File manager. Redux also detects insertion and removal of controller memory units. | Expose memory units as copy destinations and test insertion, copying and removal. |
| **⬜ Open** | Choose a ROM and launch its emulator | Omega can browse and launch installed emulator applications. Redux also associates ROMs with a default emulator. | Direct ROM launch is a candidate for the next feature. |
| **⬜ Open** | Per-game settings | Redux remembers launch options including forced video region and trainer choices. Omega currently launches the installed XBE. | Decide which options belong in the Games context menu. |
| **⬜ Open** | Cooling controls | Redux implements temperature-driven fan control and a manual override. | An equivalent Omega control has yet to be implemented and tested. |

For controller navigation and setup, see the [Xbox guide](README.md). The [Redux ROM launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp), [per-game launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/XBELauncher.cpp) and [Omega storage provider](port/xbmc/platform/xbox/storage/XboxStorageProvider.cpp) show the implementation boundaries.

Compare the original NXDK port’s [roadmap and open issues](KODI4XBOX-PARITY.md). For per-profile saves and game artwork compatibility, see [XBMC4Gamers parity](XBMC4GAMERS-PARITY.md).
