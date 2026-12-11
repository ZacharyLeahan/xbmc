# Snowboard Kids 2 on the original Xbox

Tested on December 11, 2026 with the Omega XODK application, an Xbox controller via ESP-KVM and Cam Link HDMI output. The existing Nintendo 64 entry was a Surreal64 ZIP. For the native test, the console's own SHA-1-verified raw cartridge was copied into the Surreal64 ROM folder with the same filename stem. Refreshing the N64 index grouped both files under the existing title and artwork.

| Check | Physical Xbox result |
| --- | --- |
| Browse and launch the archive | Passed. The chooser offered emulator play and explained the local raw cartridge requirement. Browsing created no native install folder. Surreal64 displayed the loading screen and the game's Racdym intro. |
| Discover the raw cartridge | Passed. The filtered Nintendo 64 library showed one row, its existing artwork and “Native port available”. Both emulator choices remained. A metadata-keyed ROM match was present in the Kodi cache. |
| Set up | Passed. The confirmation named the GitHub release, its 86,630-byte ZIP and the private build requirement. After confirmation the Xbox fetched the launcher over HTTPS. FTP readback found only the 221,184-byte `default.xbe` in `E:\KodiPorts\SK2`, with SHA-256 `ae947898057a626458ad29475becd38beaed36da461bf2006c3563ab4d176895`. |
| Missing companion | Passed. “Launcher installed — game build required” displayed the exact destination. The drive picker accepted the player's local `game.xbe`. The installed copy matched the original byte for byte. |
| Indexed path and gameplay | Passed. The launcher displayed `F:\Emulators\Surreal64CE B6.0\Roms\Snowboard Kids 2 (PJ64x14-5.10).z64`. The same path was read back from `E:\UDATA\534B3202\launcher-rom.txt`. Start opened Race mods. With Quick Start selected, Story reached Sunny Mountain and the rider progressed down the course on lap 1. |
| Return and history | Passed. The game's controller dashboard shortcut returned to Redux. Reopening Kodi restored the filtered N64 entry. The history database recorded emulator play against the indexed ZIP and native play against the indexed raw ROM. |
| Repeat native play | Passed on the revised test XBE. Two successive launches from the restored N64 row went directly to the installed launcher with the indexed ROM already selected. Start reached Race mods again. Between launches, FTP readback confirmed the installed launcher retained its SHA-256 and original modification time, and the private companion still matched. |

The first ZIP extraction attempt exposed a missing CP437 converter in Kodi's ZIP reader. The successful setup used the XODK ZIP reader. A repeat handoff through Kodi's original synchronous network-service shutdown stalled after the ROM setting and history were written. The native handoff was revised to drain FTP transfers and launch through the existing device-path XBE helper.

## Super Mario War and the Availability filter

Tested December 11, 2026 on the physical original Xbox using XODK 0.1.11, the existing Play library, an Xbox controller via ESP-KVM, and Cam Link HDMI output. The test application was installed alongside the existing dashboard. The first discovery run used a saved **Available to install** filter. The update test used the wall's side menu and the public catalog.

| Check | Physical Xbox result |
| --- | --- |
| Discovery | The availability wall displayed one **Super Mario War** tile with **Available to install**. The confirmation showed the release asset, version, byte count and repository. |
| Cancel and retry | Cancel during download returned to the tile. FTP showed an empty destination with no active version. The retry downloaded and installed the full release. |
| Disk selection | E: had 12,451,840 bytes free, too little for the ZIP. The final installer selected F:, which had 32,020,889,600 bytes free. |
| First launch | One confirmation installed v0.4.5 and launched it. The game reached its title screen, team selection, and a live four-player match. No ROM or companion picker appeared. |
| Repeat launch | After returning to Redux and reopening Omega, Super Mario War appeared in Recently played. Selecting it opened the title screen directly. The installed executable kept its original timestamp. |
| Manual scan | **Check for game updates** fetched the fork's published catalog. FTP readback of the cached catalog matched the published mapping. With v0.4.5 installed, the scan found zero updates. |
| Older version | A test installation of the published v0.4.4 package produced one **Update available** tile. The scan reported one affected title and the filtered wall displayed one. The installed v0.4.4 still launched before updating. |
| Update | Choosing **Install game update** in the updates-only wall downloaded and verified v0.4.5. The active receipt switched after extraction. The update count fell to zero. The new XBE matched the pinned SHA-256, three sampled data files matched the release byte for byte, and the prior version folder remained. Selecting the game on the ordinary 6,779-title wall launched the updated game. |

The combined filter test selected **Amiga** and **Amstrad** under Original console and **Installed** under Availability. The dialog predicted 59 games and the wall displayed 59. After the repeat-launch test, reopening Omega selected Super Mario War at position 5,659 of 6,779. History recorded two launches against the stable catalog ID `nativeports://games/smw`, and FTP reported the same XBE timestamp before and after both launches.

Super Mario War's published ZIP contains `SuperMarioWar/default.xbe` and 1,486 files under `SuperMarioWar/data/`. Its settings use the game's Xbox save folder. The catalog uses a gamepad icon for a new discovery and preserves artwork on recognized existing rows. The Xbox runs package verification independently. Maintainers can also run `python xbox/tools/native-ports/verify_release.py smw path/to/release.zip` before publishing a catalog revision. The host verifier passed for both catalog packages, and all three emulator launch-rule tests passed.

## One-button play and optional setup

On December 11, 2026, the revised Play window was tested on the physical Xbox from the existing filtered Snowboard Kids 2 row, with the original port installation temporarily moved aside.

| Check | Physical Xbox result |
| --- | --- |
| First visit | A launched Surreal64 directly. X opened setup. Opening the build guide and backing out kept the install folder absent. The guide displayed the local build instructions and a QR code. |
| First setup | Kodi identified the indexed ROM, explained the private build requirement, and accepted a local game.xbe. The download confirmation followed file selection. Start game opened the port with the indexed ROM already selected. The controller reached Race mods and the game title screen. |
| Next launch | Reopening Kodi restored the same Nintendo 64 row. A launched the port directly. The profile preference contained port, and the launcher modification time was identical before and after the repeat launch. |
| Change version | X opened Change version with Xbox port · race mods selected. Choosing Emulator launched Surreal64. |

## Get games and Neverball

Tested December 11, 2026 on a physical 128 MiB Xbox. From Home, Play showed Get games immediately beside All games. With Super Mario War and the Snowboard Kids 2 port already installed, Get games showed one available game, Neverball.

| Check | Physical Xbox result |
| --- | --- |
| Discover and install | The controller opened the tagged release notes before download. Install and play downloaded the full 75,762,017-byte alpha.2 ZIP, verified and extracted it on F:, and launched Neverball. The game reached Easy Level 01 and the pause menu. |
| Identify a real update | A test catalog first installed the published alpha.1 package. Check for game updates then fetched public catalog revision 2 and found one affected game. The wall showed Update available and the A Play and X Update hints. |
| Read release notes | X opened the update confirmation. Release notes opened six scrollable pages for v0.2.0-alpha.2. Returning to the confirmation allowed the download. |
| Apply update | The Xbox downloaded the verified alpha.2 package and reactivated its previously verified installation folder. The updates-only view dropped from one title to zero. FTP readback matched the public catalog and confirmed the alpha.2 receipt and executable digest. |
| Carry player data | A temporary file in the older version’s Scores directory arrived byte-for-byte in the active version. Both QA copies were removed after verification. |

The standalone host verifier passed all 1,523 archive entries in both tagged Neverball ZIPs. Three emulator launch-rule tests passed. The stock 64 MiB compatibility message and the completely empty All games entry point were not exercised on physical hardware.
