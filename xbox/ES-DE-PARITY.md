# ES-DE desktop parity for the Games library

We use ES-DE on Windows to understand how players find games and maintain a collection. Windows Kodi Omega with Estuary guides how those actions look and feel on our dashboard. ES-DE credits Alec Lofquist (Aloshi) for the original EmulationStation. Rocky5’s XBMC-Emustation is a separate XBMC-based original-Xbox front end and our reference for installed console media and launcher handoffs. [Official ES-DE GitLab project](https://gitlab.com/es-de/emulationstation-de) · [ES-DE credits][credits] · [Aloshi’s original project](https://github.com/Aloshi/EmulationStation) · [XBMC-Emustation comparison](XBMC-EMUSTATION-PARITY.md)

**Evidence.** Reviewed the desktop guide and source at ES-DE revision `003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f`. The official GitLab mirror and the project’s [primary repository](https://git.es-de.org/application/es-de-frontend) pointed to this commit. Desktop behavior below is documented behavior. Xbox source refers to the reviewed default branch at `99c2ad3c83`. The physical preview results identify a later local build separately.

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named Omega workflow.

## Repair a gameplay preview

| Workflow | ES-DE on Windows | Omega today and evidence | Gap |
|---|---|---|---|
| 🟡 Find a preview for one game | Open the game’s metadata editor and choose **Scrape**. In interactive mode the player can inspect candidates, refine the search and choose the match. Video is a selectable media type. [Single-game scraper][single] · [Match review][review] · [Media options][scraper] | Omega can resolve installed clips and try another version of a grouped game. On default-branch code a clip could decode while the tile still showed its cover. On local build `e6a9976f7f`, Cam Link showed recovered clips playing on the focused Games wall tile. A genuinely missing clip left its cover visible. [Decoder](port/xbmc/programs/GamePreview.cpp) · [Physical test](XBMC-EMUSTATION-PARITY.md#physical-xbox-preview-results) | Proposed **Find missing preview** belongs in the game’s Kodi context menu. Check local media and grouped versions first. If a lookup is needed, show title, system and candidate image in an Estuary selection dialog. Allow refine, accept or cancel. Verify the accepted clip visibly plays on return to the same tile. [Kodi context menu](../addons/skin.estuary/xml/DialogContextMenu.xml) · [Selection dialog](../addons/skin.estuary/xml/DialogSelect.xml) |
| ⬜ Repair missing previews in a batch | The multi-scraper can limit a run to selected systems and **No game video**. Interactive mode can auto-accept a single match and stop on ambiguous or empty results. [Multi-scraper][multi] · [Search modes and filters][review] | A physical wall audit counted 6,760 distinct tiles. After local recovery, 6,105 resolved directly, one through a grouped version only, and 654 remained unresolved. Those are file-resolution counts. Representative visible playback was checked separately. [Audit and playback criteria](XBMC-EMUSTATION-PARITY.md#physical-xbox-preview-results) | Show the unresolved **tile** count before starting. Exclude a tile whose alternate version supplies a working clip. Queue ambiguous matches for review, leave skipped entries unresolved and refresh the count after accepted repairs. This dashboard queue is proposed. |

## View a game’s media full screen

| ES-DE on Windows | Omega today and evidence | Gap |
|---|---|---|
| X from the game list opens the full-screen viewer. An available video starts first. Left and Right browse images including front cover, back cover and screenshot. Up opens an available PDF manual, and Down returns to the media. [Game media viewer][viewer] | **🟡 Partial.** Games shows covers, gameplay previews and a synopsis in supported views. On the later physical build, moving focus stopped the preview and the next title could play its own clip. [Games views](port/addons/skin.estuary/xml/MyPrograms.xml) · [Physical preview results](XBMC-EMUSTATION-PARITY.md#physical-xbox-preview-results) | Add one controller action on the selected game to browse its available video, covers, screenshots and manual. Skip missing assets and restore the exact tile on Back. **🔍 Unverified:** acceptable PDF page-render time and memory use on a 64 MiB Xbox. |

## Build a collection across consoles

| ES-DE on Windows | Omega today and evidence | Gap |
|---|---|---|
| ES-DE provides automatic All games, Favorites and Last played collections. In a named custom collection, the player enters edit mode and adds or removes individual games from different systems. [Automatic collections][auto] · [Custom collection editing][custom] | **🟡 Partial.** Omega has a mixed Games wall, recently played and filters that can span consoles. The Games filter applies its current selections to the library. A named, persistent collection of those rules is proposed. [Grouping](port/xbmc/platform/xbox/filesystem/SnesLibrary.cpp) · [Filter logic](port/xbmc/programs/GUIWindowPrograms.cpp) | **Save this filter** would store the criteria under a player-chosen name. Reopening it after a library update would include newly copied matching games automatically. ES-DE’s documented custom collections have manually curated membership. A manually pinned list and a saved rule set answer different browsing needs. |

## Omega strengths to preserve

- **Know the result before pressing A.** Omega predicts each option’s count, combines choices within one field with OR, and intersects different fields with AND. Keep those semantics when saving or reopening a filter. [Filter implementation](port/xbmc/programs/GUIWindowPrograms.cpp)
- **One cover per game, with a choice at launch.** Omega can group recognized installations and remember the selected version. Redux already remembers emulator choices, and XBMC-Emustation preserves system-specific launch pairs. Keep the chosen launch version independent of which version supplies the preview. [Omega hardware checks](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library) · [Redux launcher][redux] · [Emustation launcher][emu]
- **Keep controller scrolling responsive.** XBMC4Gamers displays the current sort letter while scrolling. Omega’s physical tests measured trigger travel at different pressures and observed movement after release. Measure stopping distance and cover display again with repair or viewer work active. **🔍 Unverified:** a matched performance comparison across all three Xbox dashboards. [XBMC4Gamers indicator][gamers] · [Omega hardware measurements](OMEGA-PARITY.md#games-and-estuary)

## Next two improvements, ranked for controller browsing

1. **Find missing preview, then reuse the same review dialog for batch repair.** This addresses a measured gap on 654 tiles. On an original Xbox, start with one missing clip, one ambiguous match and one working grouped-only clip. The queue should count two unresolved tiles. Accept the first, skip the ambiguous one and confirm the count falls to one. Reopen the wall, see moving footage on the repaired tile, and scroll away without a stall.
2. **Save this filter.** This removes repeated controller input every time a player returns to a favourite slice of a large library. Save two genres and one publisher across consoles. Restart, copy in one matching and one nonmatching game, then update the library. Reopening the named collection should restore all checked values, add exactly one tile, and show the same count as applying the filter by hand.

[single]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/USERGUIDE.md#user-content-single-game-scraper
[review]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/USERGUIDE.md#user-content-scraping-process
[scraper]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/USERGUIDE.md#user-content-scraper
[multi]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/USERGUIDE.md#user-content-multi-scraper
[viewer]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/USERGUIDE.md#user-content-game-media-viewer
[auto]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/USERGUIDE.md#user-content-automatic-collections
[custom]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/USERGUIDE.md#user-content-custom-collections
[credits]: https://git.es-de.org/application/es-de-frontend/src/commit/003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f/CREDITS.md
[redux]: https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp
[emu]: https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/launcher.py
[gamers]: https://github.com/Rocky5/XBMC4Gamers/blob/f99d9de56e861adc1c1eaec77f4bbb076b110e95/Mod%20Files/skins/Profile/xml/Includes.xml
