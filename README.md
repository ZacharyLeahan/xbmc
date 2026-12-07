# Kodi Omega for the original Xbox

This port brings Kodi 21.3 Omega’s movie library and Estuary interface to the original Xbox, alongside a Games library for native Xbox titles, ports and emulated games. On a physical console, the XODK build browses movies by genre, resumes local movies with stereo sound, browses games by cover and transfers files over FTP. The Games wall can launch directly into supported emulators. A Sega 32X fighting game reached a playable fight from its tile.

## Project intent

Windows Kodi Omega is our first reference for the skin, navigation, and controller conventions. ES-DE is our reference for game discovery and library maintenance. For original-Xbox behavior, we look to XBMC4Xbox Redux, Rocky5’s XBMC4Gamers, and Rocky5’s XBMC-Emustation.

For a proposed **Find missing preview** action, we’d follow ES-DE’s match review, open it from Kodi’s existing context menu and selection dialog, and use the Xbox projects to locate installed media. We’d then test on the console that scrolling stays responsive and the clip plays on the focused cover. [ES-DE workflow comparison](xbox/ES-DE-PARITY.md)

Use the earlier Kodi4Xbox NXDK roadmap to track the porting problems both projects face. Measure browsing and playback on a 64 MiB configuration and report expanded-memory results separately so owners know what to expect on their console.

## Getting started

Install it alongside your existing dashboard. Native 720p menus are opt-in. The current XODK build passed five movie stop/resume cycles on a physical Xbox and returned to Redux with an idle FTP client and during a download. A separate NXDK build is available for comparison.

[Xbox build and setup](xbox/README.md) · [Games library and artwork setup](xbox/GAMES-ARTWORK.md) · [Blu-ray encoding settings](xbox/BLURAY-ENCODING.md)

To add an Xbox game, copy its folder to a configured Games source over FTP and choose **Games → Update library**. On hardware, a title search found the newly installed game and launched it from its cover. On a warm reopen of the Xbox collection, the first 15 covers appeared together about 0.62 seconds after the controller command. Omega also imports XBMC-Emustation lists and remembers your choice when a game has multiple versions. [Retail Games results](xbox/REDUX-PARITY.md)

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
| [ES-DE desktop](xbox/ES-DE-PARITY.md) | Game discovery, preview repair, media viewing and collections |
| [XBMC4Xbox Redux](xbox/REDUX-PARITY.md) | Games, save management, FTP and dashboard behavior |
| [XBMC4Gamers](xbox/XBMC4GAMERS-PARITY.md) | Per-profile saves, artwork, synopsis metadata and game utilities |
| [XBMC-Emustation](xbox/XBMC-EMUSTATION-PARITY.md) | Cross-console discovery, artwork, gameplay previews and direct launch |
| [Kodi4Xbox NXDK port](xbox/KODI4XBOX-PARITY.md) | Original roadmap, implementation progress and open issues |

## Project credits

The Games launcher also builds on Rocky5’s XBMC-Emustation game-list conventions and Antonic901’s XBMC4Xbox Redux emulator-selection work. [Compatibility, setup and source credits](xbox/GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library)

* Team Kodi, the XBMC Foundation and contributors maintain the upstream media center and Estuary. This fork tracks their Omega maintenance branch, starting from the 21.3 release. [Synced upstream revision](https://github.com/xbmc/xbmc/commit/f8815ee40f49a700c047982d752be4b2a61420e2) [Upstream Kodi features and documentation](https://github.com/xbmc/xbmc/blob/21.3-Omega/README.md)
* Nikola Antonić (antonic901) and the kodi4xbox contributors developed the original NXDK port in a separate repository. Its code reached this fork through Zach’s earlier playback work. [kodi4xbox](https://github.com/xbmc4xbox/kodi4xbox) · [XboxDev project listing](https://github.com/XboxDev/nxdk/wiki/Projects-using-nxdk) · [Earlier playback fork](https://github.com/ZacharyLeahan/kodi4xbox)
* XboxDev and the nxdk community built the open-source SDK. Koos (kooscode) and contributors started XODK as an nxdk fork. This port adapts Koos’s MPEG-2 decoder. [nxdk](https://github.com/XboxDev/nxdk) · [XODK lineage](https://github.com/kooscode/xodk#standing-on-the-shoulders-of-nxdk)
* Nikola Antonić and the Redux contributors maintain the original-XDK-based dashboard used as the console reference. [XBMC4Xbox Redux](https://github.com/antonic901/xbmc4xbox-redux)
* HVR88 created the Monochrome Gaming Logos collection used for the Games platform picker and badges. [Original collection](https://github.com/HVR88/Monochrome-Gaming-Logos) · [Xbox logo credits and individual sources](xbox/GAME-LOGO-CREDITS.md)

## Licensing

Kodi Omega for the original Xbox is free and open-source software under GPL-2.0-or-later. We prefer MIT for independently authored Xbox components that can be offered separately. Look for an explicit MIT notice in the file. [Xbox source and artwork licenses](xbox/LICENSE-CREDITS.md) · [Kodi license](LICENSE.md)
