# ES-DE desktop parity for the Games library

We use ES-DE on Windows to understand how players find games and maintain a collection. Windows Kodi Omega with Estuary guides how those actions look and feel on our dashboard. ES-DE credits Alec Lofquist (Aloshi) for the original EmulationStation. Rocky5’s XBMC-Emustation is a separate XBMC-based original-Xbox front end and our reference for installed console media and launcher handoffs. [Official ES-DE GitLab project](https://gitlab.com/es-de/emulationstation-de) · [ES-DE credits][credits] · [Aloshi’s original project](https://github.com/Aloshi/EmulationStation) · [XBMC-Emustation comparison](XBMC-EMUSTATION-PARITY.md)

**Evidence.** Reviewed the desktop guide and source at ES-DE revision `003f14403d9bfb981fbbc74c55ab5c23e6ec1a7f`. The official GitLab mirror and the project’s [primary repository](https://git.es-de.org/application/es-de-frontend) pointed to this commit. Desktop behavior below is documented behavior. The original Xbox comparison used revision `99c2ad3c83`. The bulk repair and on-console audit were tested at [Xbox revision a29de384b3](https://github.com/ZacharyLeahan/xbmc-nxdk/commit/a29de384b3).

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named Omega workflow.

ES-DE’s online multi-scraper is the reference for acquiring absent footage. Rocky5’s Xbox projects supply precedents for installing and finding local media. The comparisons below credit each workflow separately. [Desktop multi-scraper][multi] · [Xbox artwork installation](XBMC4GAMERS-PARITY.md) · [Xbox preview discovery](XBMC-EMUSTATION-PARITY.md)

**🟡 Partial · Repeated Games wall previews.** On the wall, both selected previews showed the correct clip across 30 cycles in 64 MiB xemu. This supplies a baseline for a full-screen viewer that returns to the selected tile. Viewer memory and return behavior still need their own test. [64 MiB xemu preview results](tools/preview-memory/RESULTS.md)

🟡 **Browsing after preview discovery.** On the physical Xbox, a missing preview retained its cover and the next playable selection showed motion. After rapid scrolling, one indexed preview still had a late start. Track time to visible motion independently from whether the library has found a file. [Controller and HDMI observations](tools/games-wall-timing/RESULTS.md#preview-behavior)

For remote use of the same console, the Xbox also serves the Chorus2 movie UI to a phone on its tailnet. The ES-DE comparison below covers the Games library. [Remote browser evidence](OMEGA-PARITY.md#chorus2-over-tailscale)

## Repair a gameplay preview

| Workflow | ES-DE on Windows | Omega today and evidence | Gap |
|---|---|---|---|
| 🟡 Find a preview for one game | Open the metadata editor and choose **Scrape**. Review candidates, refine the search and select a match. Video is a selectable media type. [Single-game scraper][single] · [Match review][review] | In the Games context menu, **Find missing preview** checks whether an installed version supplies a decodable clip. For a missing clip it searches local media folders by title. Refine the search or browse a drive, review the filename and location, then confirm. Omega checks that the clip decodes before saving the choice in the current profile. [Repair dialog](port/xbmc/programs/GamePreviewRepair.cpp) · [Wall playback](port/xbmc/programs/GamePreview.cpp) | Acquiring footage still requires a separate download or copy when the clip is absent from the Xbox. |
| 🟡 Review missing previews in a batch | Limit the multi-scraper to selected systems and **No game video**. Interactive mode can pause for ambiguous or empty results. [Multi-scraper][multi] · [Search modes][review] | **Audit game media** in the Games side menu checks thumbnails and previews together. It offers one confirmation for unique, decodable full-title matches in the same console’s media pack, individual review for possible matches, and a CSV of unresolved assets. [Controller workflow](GAMES-ARTWORK.md#audit-thumbnails-and-gameplay-previews-with-a-controller) **Review missing previews** in the context menu checks the current filtered wall. It shows the unresolved tile count, excludes working grouped versions, and updates the count after each accepted match. Back skips a candidate without changing the game. [Review queue](port/xbmc/programs/GamePreviewRepair.cpp) · [Profile storage](port/xbmc/platform/xbox/filesystem/XboxGameLibrary.cpp) | In a physical 128 MiB Xbox test, auditing the full library took about 12 minutes. The 64 MiB full-library timing remains 🔍 Unverified. Online media acquisition is open. |

**Physical Xbox check.** A filtered wall contained three temporary titles. One played through a grouped version, leaving two in the review queue. Accepting a local XMV reduced the count to one. After restarting Omega, Cam Link showed moving footage on the repaired tile. The remaining title offered two candidates. Back left it unresolved, and moving focus to it restored the fallback image. The active catalog was backed up for this test. These results cover local repair on the XODK player. The previous library-wide [coverage audit](XBMC-EMUSTATION-PARITY.md#physical-xbox-preview-results) measured file resolution separately.

**Bulk audit on the physical Xbox.** The XODK player decoded every thumbnail and found playable previews for most tiles, including clips supplied by grouped versions. The CSV and dashboard agreed on which missing previews had local candidates. A separate four-title test offered four exact matches. One confirmation saved two covers and two clips. Cam Link showed both repaired tiles playing as focus moved between them. Two competing clips for a third title stayed in review. The original catalog was restored and verified byte-for-byte before the full-library retest.

## Browse gameplay from the Games wall

ES-DE lets players skip clips in its video screensaver, launch the game on screen or jump to its library entry. Omega applies that idea to the current Games results. Open the side menu and choose **Browse gameplay**. Left and Right step through the shuffled games, A uses the regular launch and version chooser, Y highlights the game on the wall, and B returns to the starting tile. Clips use the existing muted preview decoder. Each grouped game occupies one place in the shuffle. [Official ES-DE walkthrough](https://www.youtube.com/watch?v=0N0suM40Lrs&t=135s) · [Xbox Games implementation](port/xbmc/programs/GUIWindowPrograms.cpp)

**Physical Xbox check.** The Cam Link showed moving clips on the Games wall. Right switched games, Left returned to the previous clip, Y highlighted that game on the wall, and B restored the starting selection. A separate run opened the Xbox platform, played a preview and launched a native title. The multi-version chooser uses the existing Games launch path and still needs a separate browser test.

## View a game’s media full screen

| ES-DE on Windows | Omega today and evidence | Gap |
|---|---|---|
| X from the game list opens the full-screen viewer. An available video starts first. Left and Right browse images including front cover, back cover and screenshot. Up opens an available PDF manual, and Down returns to the media. [Game media viewer][viewer] | **🟡 Partial.** Games shows covers, gameplay previews and a synopsis in supported views. On the later physical build, moving focus stopped the preview and the next title could play its own clip. [Games views](port/addons/skin.estuary/xml/MyPrograms.xml) · [Physical preview results](XBMC-EMUSTATION-PARITY.md#physical-xbox-preview-results) | Add one controller action on the selected game to browse its available video, covers, screenshots and manual. Skip missing assets and restore the exact tile on Back. **🔍 Unverified:** acceptable PDF page-render time and memory use on a 64 MiB Xbox. |

## Build a collection across consoles

| ES-DE on Windows | Omega today and evidence | Gap |
|---|---|---|
| ES-DE provides automatic All games, Favorites and Last played collections. In a named custom collection, the player enters edit mode and adds or removes individual games from different systems. [Automatic collections][auto] · [Custom collection editing][custom] | **🟡 Partial.** Omega has a mixed Games wall, recently played and filters that can span consoles. The Games filter applies its current selections to the library. A named, persistent collection of those rules is proposed. [Grouping](port/xbmc/platform/xbox/filesystem/SnesLibrary.cpp) · [Filter logic](port/xbmc/programs/GUIWindowPrograms.cpp) | **Save this filter** would store the criteria under a player-chosen name. Reopening it after a library update would include newly copied matching games automatically. ES-DE’s documented custom collections have manually curated membership. A manually pinned list and a saved rule set answer different browsing needs. |

## Omega strengths to preserve

[Physical Games wall measurements](tools/games-wall-timing/RESULTS.md) cover trigger release, visible artwork, delayed previews and the stock-memory xemu check.

- **Preview the filter count.** Omega combines choices within a field with OR and across fields with AND. A genre and publisher query predicted the exact number of results shown on the TV. [Games filter test](OMEGA-PARITY.md#lan-mcp-dashboard-access)
- **One cover per game, with a choice at launch.** Omega can group recognized installations and remember the selected version. Redux already remembers emulator choices, and XBMC-Emustation preserves system-specific launch pairs. Keep the chosen launch version independent of which version supplies the preview. [Omega hardware checks](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library) · [Redux launcher][redux] · [Emustation launcher][emu]
- **Keep controller scrolling responsive.** XBMC4Gamers displays the current sort letter while scrolling. Omega’s physical tests measured trigger travel at different pressures. A paired 14-hold run kept the last polled index at release and measured a 732 ms median for all surrounding covers to settle. Measure stopping distance and cover display again with repair or viewer work active. **🔍 Unverified:** a matched performance comparison across all three Xbox dashboards. [XBMC4Gamers indicator][gamers] · [Omega hardware measurements](OMEGA-PARITY.md#games-and-estuary)

**🔍 Unverified · Media viewer memory budget.** The 64 MiB xemu Games wall had as little as 4,112 KiB free during the optimized trigger test. A viewer prototype can use that fixture to measure the additional cost of opening a cover, starting a preview and returning to the exact selected tile. Record peak texture bytes in the viewer and free RAM after repeated returns. The current measurement covers the wall only. [Artwork measurements](KODI4XBOX-PARITY.md#ten-pass-artwork-and-home-control)

## Next two improvements, ranked for controller browsing

1. **Acquire genuinely absent footage.** Extend the local review workflow with an opt-in lookup. On an original Xbox, choose a title with no installed clip, inspect two proposed matches and download the selected video. Cancel a second lookup and verify its game remains unresolved. Reopen the wall and confirm the accepted clip visibly plays.
2. **Save this filter.** Save two genres and one publisher across consoles. Restart, copy in one matching and one nonmatching game, then update the library. Reopening the named collection should restore all checked values, add exactly one tile, and show the same count as applying the filter by hand.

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
