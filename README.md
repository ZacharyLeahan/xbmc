# Kodi Omega for the original Xbox

This port brings Kodi 21.3 Omega’s movie library and Estuary interface to the original Xbox, alongside a Games library for native Xbox titles, ports and emulated games. On a physical console, the XODK build browses movies by genre, resumes local movies with stereo sound, browses games by cover and transfers files over FTP. The Games wall can launch directly into supported emulators. A Sega 32X fighting game reached a playable fight from its tile.

Install it alongside your existing dashboard. Native 720p menus are opt-in. The current XODK build passed five movie stop/resume cycles on a physical Xbox and returned to Redux with an idle FTP client and during a download. A separate NXDK build is available for comparison.

**Getting started:** [Xbox build and setup](xbox/README.md) · [Games library and artwork setup](xbox/GAMES-ARTWORK.md) · [Blu-ray encoding settings](xbox/BLURAY-ENCODING.md)

To add an Xbox game, copy its folder to a configured Games source over FTP and choose **Games → Update library**. On hardware, a title search found the newly installed game and launched it from its cover. On a warm reopen of the Xbox collection, the first 15 covers appeared together about 0.62 seconds after the controller command. Omega also imports XBMC-Emustation lists and remembers your choice when a game has multiple versions. [Retail Games results](xbox/REDUX-PARITY.md)

## Project intent

Bring Kodi Omega to the original Xbox with a dashboard that makes it easy to find a movie or game and start it from the couch. The earlier Kodi4Xbox roadmap helps us track the porting problems both projects face.

### Design principles

- **Stay current and contribute back.** Follow Team Kodi’s Omega maintenance branch, the latest XboxDev/nxdk revision, and the latest XODK release. Pin the exact revisions we build and test. At SDK updates and periodically between them, revisit local fixes. When a fix belongs in NXDK or XODK and could help other projects, prepare a small reproduction and propose it upstream.
- **Start with Windows Omega.** For shared features, try the flow in stock Windows Kodi with Estuary first and preserve familiar behavior. For an Xbox-specific need, look to Rocky5’s XBMC4Gamers and Nikola Antonić’s XBMC4Xbox Redux. Reuse proven work where it fits and credit its source.
- **Speak the player’s language.** Use **Games** for the library and **Console** for the system a game came from. Show one cover per game. If several playable versions are installed, offer the choice at launch and remember the selection.
- **Make browsing feel immediate.** Trigger scrolling should respond as soon as the player presses and stop on release. Applying a filter should show the matching games and their first page of covers together. Measure both controller response and cover display on a full library at 64 MiB, and report expanded-memory results separately.
- **Show what each filter choice will do.** Keep selections checked as the player moves between fields. Combine values within a field with OR and fields with AND. For example, Action or Racing plus Activision means either genre published by Activision. Offer values compatible with the other fields and show the resulting game count beside each option before the player selects it.
- **Keep the path from cover to gameplay short.** Show the box art immediately. When a gameplay clip is available, play it after focus settles and stop it when the player moves away. Selecting the game should open it directly. Handle the launcher, emulator, and ROM handoff behind the scenes.

[Contributing to the Xbox port](xbox/CONTRIBUTING.md) · [Working in this repository](AGENTS.md)

## Xbox SDK revisions

| Build | SDK version | Upstream commit |
| --- | --- | --- |
| Hardware-tested Kodi player | Koos’s [XODK v0.1.11](https://github.com/kooscode/xodk/releases/tag/v0.1.11) | [`384362beb7613fea3a4dabc43f4b5b6ab648748e`](https://github.com/kooscode/xodk/commit/384362beb7613fea3a4dabc43f4b5b6ab648748e) |
| NXDK comparison build | XboxDev/nxdk, pinned by commit, plus local runtime and library patches | [`848bc0e9b4cfbc07905b95acd63d7a08f82f89dc`](https://github.com/XboxDev/nxdk/commit/848bc0e9b4cfbc07905b95acd63d7a08f82f89dc) |

The pinned NXDK runtime passed all 12 exception, RTTI and library checks in xemu. [Runtime validation](xbox/port/tools/nxdk/VALIDATION.md)

The NXDK comparison build requires patches for C++ exceptions and RTTI, among other compatibility changes. [NXDK patch provenance](xbox/port/tools/nxdk/README.md)

## Feature comparisons

| Reference | What we compare |
| --- | --- |
| [Windows Kodi Omega](xbox/OMEGA-PARITY.md) | Estuary, movie filtering, playback, seeking and resume |
| [XBMC4Xbox Redux](xbox/REDUX-PARITY.md) | Games, save management, FTP and dashboard behavior |
| [XBMC4Gamers](xbox/XBMC4GAMERS-PARITY.md) | Per-profile saves, artwork, synopsis metadata and game utilities |
| [Kodi4Xbox NXDK port](xbox/KODI4XBOX-PARITY.md) | Original roadmap, implementation progress and open issues |

## Project credits

The Games launcher also builds on Rocky5’s XBMC-Emustation game-list conventions and Antonic901’s XBMC4Xbox Redux emulator-selection work. [Compatibility, setup and source credits](xbox/GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library)

* Team Kodi, the XBMC Foundation and contributors maintain the upstream media center and Estuary. This fork tracks their Omega maintenance branch, starting from the 21.3 release. [Synced upstream revision](https://github.com/xbmc/xbmc/commit/f8815ee40f49a700c047982d752be4b2a61420e2) [Upstream Kodi features and documentation](https://github.com/xbmc/xbmc/blob/21.3-Omega/README.md)
* Nikola Antonić (antonic901) and the kodi4xbox contributors developed the original NXDK port in a separate repository. Its code reached this fork through Zach’s earlier playback work. [kodi4xbox](https://github.com/xbmc4xbox/kodi4xbox) · [XboxDev project listing](https://github.com/XboxDev/nxdk/wiki/Projects-using-nxdk) · [Earlier playback fork](https://github.com/ZacharyLeahan/kodi4xbox)
* XboxDev and the nxdk community built the open-source SDK. Koos (kooscode) and contributors started XODK as an nxdk fork. This port adapts Koos’s MPEG-2 decoder. [nxdk](https://github.com/XboxDev/nxdk) · [XODK lineage](https://github.com/kooscode/xodk#standing-on-the-shoulders-of-nxdk)
* Nikola Antonić and the Redux contributors maintain the original-XDK-based dashboard used as the console reference. [XBMC4Xbox Redux](https://github.com/antonic901/xbmc4xbox-redux)
* HVR88 created the Monochrome Gaming Logos collection used for the Games platform picker and badges. [Original collection](https://github.com/HVR88/Monochrome-Gaming-Logos) · [Xbox logo credits and individual sources](xbox/GAME-LOGO-CREDITS.md)
