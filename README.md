# Kodi Omega for the original Xbox

This port brings Kodi 21.3 Omega’s movie library and Estuary interface to the original Xbox, alongside a Games library for native Xbox titles, ports and emulated games. On a physical console, the XODK build browses movies by genre, resumes local movies with stereo sound, browses games by cover and transfers files over FTP. The Games wall can launch directly into supported emulators. A Sega 32X fighting game reached a playable fight from its tile.

## Project intent

Windows Kodi Omega is our first reference for the skin, navigation, and controller conventions. ES-DE is our reference for game discovery and library maintenance. For original-Xbox behavior, we look to XBMC4Xbox Redux, Rocky5’s XBMC4Gamers, and Rocky5’s XBMC-Emustation.

Open **Play → All games → Audit game media** from the side menu to check installed covers and gameplay clips. Omega uses Estuary dialogs to confirm exact matches in bulk and review ambiguous ones. A CSV lists what still needs footage. [Controller guide](xbox/GAMES-ARTWORK.md#audit-thumbnails-and-gameplay-previews-with-a-controller) · [ES-DE comparison](xbox/ES-DE-PARITY.md)

Use the earlier Kodi4Xbox NXDK roadmap to track the porting problems both projects face. Measure browsing and playback on a 64 MiB configuration and report expanded-memory results separately so owners know what to expect on their console.

### Design principles

- Use fewer controller presses and fewer decisions to reach a collection. Give Home entries names that tell people where one press will take them. **Play** opens the game chooser, **Watch** opens the movie poster wall, and **Photos** opens your picture sources. Offer filters where people browse, so they can narrow a collection when they want to. Keep secondary destinations such as Weather optional in Skin settings.
- Show one cover per game. When multiple versions are installed, offer a choice at launch and remember the selection. Start a preview when focus settles and stop it when the player moves on.
- Keep filters checked across fields. Match any selected value within a field and every selected field. Show the resulting game count before selection.
- Treat responsiveness as a feature. Time what the player sees after a press, from the selection highlight to the last cover on the page. On a 128 MiB Xbox at 720p, a warm All games wall appeared in **370 ms** and moving one tile took **138 ms** (medians). Track stock 64 MiB results separately. [Responsiveness benchmarks](xbox/RESPONSIVENESS.md)
- Pin tested SDK revisions. Revisit local fixes when updating either SDK and send generally useful fixes upstream with a small reproduction.

## Getting started

Install it alongside your existing dashboard. Native 720p menus are opt-in. The current XODK build passed five movie stop/resume cycles on a physical Xbox and returned to Redux with an idle FTP client and during a download. A separate NXDK build is available for comparison.

[Xbox build and setup](xbox/README.md) · [Games library and artwork setup](xbox/GAMES-ARTWORK.md) · [Blu-ray encoding settings](xbox/BLURAY-ENCODING.md)

To build a movie wall, open **Watch → Find movie artwork** and choose your movie folder. The XODK build looks up titles and saves posters on the console. In an existing library, open **Watch → Options → Find movie artwork**. [Movie artwork guide](xbox/README.md#movie-artwork)

To add an Xbox game, copy its folder to a configured Games source over FTP and choose **Play → Update library**. On hardware, a title search found the newly installed game and launched it from its cover. On a warm reopen of the Xbox collection, the first 15 covers appeared together about 0.62 seconds after the controller command. Omega also imports XBMC-Emustation lists and remembers your choice when a game has multiple versions. [Retail Games results](xbox/REDUX-PARITY.md)

[Contributing to the Xbox port](xbox/CONTRIBUTING.md) · [Working in this repository](AGENTS.md)

## Xbox SDK revisions

Each SDK has a report tracking proposed fixes, test evidence and when local workarounds can be retired.

| Build | SDK version | Upstream commit | Upstream patch candidates |
| --- | --- | --- | --- |
| Hardware-tested Kodi player | Koos’s [XODK v0.1.11](https://github.com/kooscode/xodk/releases/tag/v0.1.11) | [`384362beb7613fea3a4dabc43f4b5b6ab648748e`](https://github.com/kooscode/xodk/commit/384362beb7613fea3a4dabc43f4b5b6ab648748e) | [XODK candidates](xbox/XODK-UPSTREAM-CANDIDATES.md) |
| NXDK comparison build | XboxDev/nxdk, pinned by commit, plus local runtime and library patches | [`848bc0e9b4cfbc07905b95acd63d7a08f82f89dc`](https://github.com/XboxDev/nxdk/commit/848bc0e9b4cfbc07905b95acd63d7a08f82f89dc) | [NXDK candidates](xbox/NXDK-UPSTREAM-CANDIDATES.md) |

The pinned NXDK runtime passed all 12 exception, RTTI and library checks in xemu. [Runtime validation](xbox/port/tools/nxdk/VALIDATION.md)

The NXDK comparison build requires patches for C++ exceptions and RTTI, among other compatibility changes. [NXDK patch provenance](xbox/port/tools/nxdk/README.md)

## Remote control

Open Chorus2 from a browser on the same LAN to browse movies and control playback on the Xbox. For an MCP client, enable HTTP and LAN MCP under **Settings → Services → Control**. The `games` tool searches the library by attributes such as publisher and reports play count and last-played time. The `dashboard` tool reports the current Kodi state. [LAN setup and example queries](xbox/README.md#lan-mcp-dashboard-status)

To reach Kodi outside your home with an SSH-enabled build, open **Settings → Services → Remote access → Pair a phone**. The QR code opens a guide to connect your ngrok account. Point a Streamable HTTP client at `https://YOUR_DOMAIN/mcp` and authenticate with the MCP bearer token. The endpoint is available while Kodi is running. [Xbox tunnel setup](xbox/tools/xssh-xodk/README.md) · [Remote control roadmap](https://github.com/ZacharyLeahan/xbmc-nxdk/issues/29)

**Chorus2 over Tailscale (XODK).** Connect the Xbox from **Settings → Services → Remote access → Set up Tailscale**. A phone on the same tailnet can then open Chorus2 away from home while Kodi runs. [TV and phone setup](xbox/README.md#tailscale-phone-setup) · [Hardware results](xbox/OMEGA-PARITY.md#chorus2-over-tailscale)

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

Team Kodi and the Really Slick authors provide the graphical screensaver references. The Xbox guide lists the adaptations, source revisions, licenses and controller behavior. [Xbox screensavers](xbox/SCREENSAVERS.md)

The ES-DE team’s interactive scraper guided our match-review workflow. ES-DE credits Aloshi for the original EmulationStation. Rocky5 and contributors established two Xbox precedents we use: bulk artwork and video installation in XBMC4Gamers, and per-console media packs with focus-triggered playback in XBMC-Emustation. Omega implements its own decoder checks, grouped-version accounting and missing-media export. [ES-DE credits and comparison](xbox/ES-DE-PARITY.md) · [XBMC4Gamers installer](https://github.com/Rocky5/XBMC4Gamers/blob/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/system/scripts/XBMC4Gamers%20Extras/Run%20Artwork%20Installer/resources/lib/default.py) · [XBMC-Emustation preview player](https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/auto_play_preview.py)

* Jez500 and Team Kodi provide the Chorus2 browser UI. Cameron Malone’s MicroLink supplies the embedded control handshake, peer access rules and Daniel Hope’s WireGuard driver for lwIP. The Xbox uses Koos’s XODK network stack. [Chorus2](https://github.com/xbmc/chorus2) · [MicroLink](https://github.com/CamM2325/microlink/tree/ebfd26ac770422f84492756efc298a11363d0f30) · [WireGuard for lwIP](https://github.com/smartalock/wireguard-lwip) · [XODK](https://github.com/kooscode/xodk)
* Project Nayuki’s QR encoder and libspng produce the scannable setup image. The official Tailscale client provided the independent test peer. [QR Code generator](https://github.com/nayuki/QR-Code-generator) · [libspng](https://github.com/randy408/libspng) · [Tailscale](https://github.com/tailscale/tailscale) · [Network, JSON and license credits](xbox/LICENSE-CREDITS.md#remote-browser-access)
* Team Kodi, the XBMC Foundation and contributors maintain the upstream media center and Estuary. This fork tracks their Omega maintenance branch, starting from the 21.3 release. [Synced upstream revision](https://github.com/xbmc/xbmc/commit/f8815ee40f49a700c047982d752be4b2a61420e2) [Upstream Kodi features and documentation](https://github.com/xbmc/xbmc/blob/21.3-Omega/README.md)
* Nikola Antonić (antonic901) and the kodi4xbox contributors brought Kodi’s GUI, fonts, textures and Home screen to the original Xbox in the original NXDK port. Its code reached this fork through Zach’s earlier playback work. [kodi4xbox](https://github.com/xbmc4xbox/kodi4xbox) · [XboxDev project listing](https://github.com/XboxDev/nxdk/wiki/Projects-using-nxdk) · [Earlier playback fork](https://github.com/ZacharyLeahan/kodi4xbox)
* jws325 and the XSSH contributors built the original Xbox SSH client. The Kodi tunnel builds libssh2 and Mbed TLS using the source lists and Xbox configuration from Zach’s NXDK fork of XSSH. [Original Xbox SSH client](https://github.com/jws325/Xbox-ssh-client) · [NXDK fork at the revision used](https://github.com/ZacharyLeahan/xbox-ssh-client-nxdk/tree/e0717c3197c38abae6c6adead82b6d2d3e94569f)
* XbFoundry’s xbdk Xbox MCP sample supplied the request nesting check used by Kodi’s MCP endpoint. [Original sample](https://github.com/XbFoundry/xbdk/blob/ff78958951abb7f3b6a5a1fa288f2c66c892fc71/samples/mcp/http.cpp) · [License notice](xbox/LICENSE-CREDITS.md)
* XboxDev and the nxdk community built the open-source SDK. Koos (kooscode) and contributors started XODK as an nxdk fork. This port adapts Koos’s MPEG-2 decoder. [nxdk](https://github.com/XboxDev/nxdk) · [XODK lineage](https://github.com/kooscode/xodk#standing-on-the-shoulders-of-nxdk)
* Nikola Antonić and the Redux contributors maintain the original-XDK dashboard that guides our emulator selection and compatibility with installed game metadata. [Redux metadata reader](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/addons/metadata.programs.xbmc4gamers/default.py) [XBMC4Xbox Redux](https://github.com/antonic901/xbmc4xbox-redux)
* HVR88 created the Monochrome Gaming Logos collection used for the Games platform picker and badges. [Original collection](https://github.com/HVR88/Monochrome-Gaming-Logos) · [Xbox logo credits and individual sources](xbox/GAME-LOGO-CREDITS.md)

## Licensing

Kodi Omega for the original Xbox is free and open-source software under GPL-2.0-or-later. We prefer MIT for independently authored Xbox components that can be offered separately. Look for an explicit MIT notice in the file. [Xbox source and artwork licenses](xbox/LICENSE-CREDITS.md) · [Kodi license](LICENSE.md)
