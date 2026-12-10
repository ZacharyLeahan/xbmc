# Game artwork on the original Xbox

The Games browser groups installations by title and original platform. Local posters, emulator media packs and profile artwork can supply a cover. The wall requests a smaller decode than the detail view so several rows fit in memory. Omega recognizes JPEG and PNG by their signatures, including PNG images with a JPG or TBN extension.

## Audit thumbnails and gameplay previews with a controller

Open **Games → All games**, press Left from the first column, and choose **Audit game media** below **Update library**. Open a console or apply a filter first to scan just that view. You can cancel during the scan.

The summary counts games, readable thumbnails, directly playable previews, previews supplied by a grouped version, and missing previews. The audit tries to decode an image or a video frame. A tile with a generic icon still needs artwork. A thumbnail and a preview missing from the same game make two entries in the repair queue.

- **Apply exact matches** saves the batch after one confirmation. A candidate must be readable, be in the original console’s media pack, and have a filename stem that matches the full game title, ignoring case. Two readable exact candidates require review. Saving a choice leaves the installed media in its original location.
- **Review possible matches** shows candidates for each unresolved asset. Check the filename and path before confirming. Back leaves the asset unresolved.
- **Needs footage or artwork** lists assets for which the pack search found no candidate. A completed scan saves a CSV in the active profile. **Export missing media** shows its filename or saves the updated queue after repairs. The CSV identifies each gap with platform, title, installation, media type and match status. Use it as a work list for gathering missing media. Rerun the audit after copying files into the pack.

Automatic matching searches each platform’s `videos` and `boxart` folders under installed XBMC-Emustation media packs on E, F and G. The audit also follows recognized system folders referenced by the current catalog for relocated packs. Omega stores accepted clip and cover choices in the profile’s `Database/GamePreviewChoices.db`. The single-game **Find missing preview** action also lets you browse to a local clip manually.

## Prepare or audit a library

Run the tools from a PC with Python 3. Image preparation and verification also require Pillow. FTP tools prompt for the password or read it from the XBOX_FTP_PASSWORD environment variable.

- Run `python xbox/tools/index-emulators.py HOST emulators.tsv` to index recognized installations and artwork. Inspect the output before copying it into the active profile. Back up a customized catalog before regenerating it.
- Run `python xbox/tools/index-cartridge-art.py HOST cartridge-art.tsv` to match installed media for the separate NES, SNES and Nintendo 64 libraries. The UTF-8 file accepts one installation path and one artwork path per line, separated by a tab. Both use Xbox drive paths. You can also add entries for native installations missing a poster. Copy the file into the profile and restart Omega.
- The seventh field of an `emulators.tsv` entry holds its gameplay clip. For standalone cartridges and native games, add a UTF-8 `game-previews.tsv` to the active profile. Each line contains the full Xbox launch path, a tab, and the full Xbox video path. An entry overrides the preview for that installation. Restart Omega to read the file. A grouped game can play a clip from another installed version. When no candidate plays, the wall keeps the cover visible.
- For CoinOPS NES collections, `prepare-nes-wall.py` accepts a CSV with columns `ROM` and `selected artwork`. Supply the ROM filename and absolute FTP path to its image. Upload the output folders `nes-wall` and `nes-covers` to the profile.
- Run `python xbox/tools/audit-emulator-art.py HOST /F/Kodi-Omega-Parity/portable_data/userdata report.csv`, adjusting the profile path for your installation. This read-only check downloads each distinct image once and reports its actual format and dimensions alongside every catalog entry. It returns a failure status for missing or unreadable artwork. Native games and the separate cartridge libraries have independent indexes.

### Importing an existing XBMC-Emustation library

Run `python xbox/tools/index-emulators.py XBOX_IP emulators.tsv` from the fork. The indexer reads existing game lists under `E:\Apps`, `F:\Apps` and `G:\Apps` in an `XBMC-Emustation/emustation` installation. For a custom installation, pass `--emustation-root /F/MyDashboard/emustation`. Use `--emulator-root` and `--rom-root` if your Emustation media lives elsewhere. Paths use Xbox FTP syntax. Generate the catalog locally and back up your current profile catalog before installing it.

For supported systems, Omega reads the emulator executable and game path already selected by the Emustation scanner. It includes an entry only when it can find both files. The indexer reads launch actions as data. It supports ordinary ROM paths and Surreal64 entries with a cartridge checksum. MAME autoboot staging, Final Burn set identifiers and ScummVM loader scripts use separate conventions. Existing Omega and CoinOPS routes remain available alongside imported versions.

For Nintendo 64, Omega checks the emulator’s `surreal.ini` (`Rom Path`) and the shared `E:\TDATA\64ce64ce\surreal-ce.ini` (`PathRoms`). If both point to the Emustation ROM folder, it uses that installation. Otherwise the indexer looks under `E:\Emulators`, `F:\Emulators` and `G:\Emulators` for a standalone installation where both paths resolve to its own `Roms` folder. It requires the named XBE, matching ROM filename and matching cartridge CRC in the installation’s INI. Ambiguous matches are skipped. Both configuration files remain under the emulator’s control. On the test Xbox, two scans resolved the same set of cartridges. Selecting one of those cartridges after restarting Omega reached the title screen directly.

When a game has several versions, select the one you want. Omega remembers the confirmed ROM and emulator pair in the current profile and highlights it the next time the chooser opens. You can still switch versions. A remembered selection records your preference; it does not certify that the game reached gameplay.

For recognized CoinOPS Mega CD and PC Engine CD builds, the scanner checks whether a small ZIP is an empty menu marker. It looks in the sibling game folder for a single ISO (Mega CD) or a single CUE with installed tracks (PC Engine CD). An ambiguous match, missing track, unknown core or path beyond the core's length limit keeps the original route.

A physical Xbox test used the installed Emustation PC Engine list. Selecting the imported version of a cartridge reached the cartridge intro. After restarting Omega, the chooser highlighted the same ROM and emulator. Each additional emulator build still needs its own gameplay check.

**Credits.** Rocky5 and the XBMC-Emustation contributors established the generated game-list format, emulator/ROM pairing and Surreal64 checksum convention consumed here. Antonic901 and the XBMC4Xbox Redux contributors provide the precedent for saving a per-game emulator choice. Omega implements these behaviors in its Python FTP indexer and XODK Games launcher. [Emustation scanner](https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/create_rom_lists.py) · [Emustation launcher](https://github.com/Rocky5/XBMC-Emustation/blob/7d8606abe6d5dbc9415f6b2f326b578ddcfdfa5a/Mod%20Files/emustation/scripts/launcher.py) · [Redux ROM launcher](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/programs/launchers/ROMLauncher.cpp)

### Arcade and Sega 32X launchers

The Arcade collection groups several launchers. A title available exclusively through the recognized MAMEoXtras 2026 route can show the MAME badge. A title shared with CoinOPS keeps one cover and identifies MAMEoXtras in the version chooser. Both cases were checked on a physical Xbox. [Arcade badge change](https://github.com/ZacharyLeahan/xbmc/pull/7)

For Sega 32X, the indexer recognizes a tested CoinOPS Sega core by its SHA-256 fingerprint. It sends the cartridge archive path to that core through `game.txt` when the path fits the core's limit. Other core builds retain their existing route. If an older catalog still sends a supported cartridge to the front end, back it up, rerun the indexer and carry forward any custom artwork or preview paths before installing the updated catalog. The 32X version reached character selection and a fight from the Games wall on a physical Xbox. [32X launch fix](https://github.com/ZacharyLeahan/xbmc/pull/8)

For Master System cartridges, the indexer also recognizes the tested CoinOPS `SMScore.xbe` build. On a physical Xbox, launching a cartridge through the front end produced an initialization error. Launching the same archive from the Games wall through this core reached gameplay. The indexer keeps the existing route for other core builds and paths too long for the core.

For homebrew or prototypes without published covers, a title screen from the exact build makes a useful alternative. Game covers, screenshots and personal catalogs stay in the user profile. See the [platform logo credits](GAME-LOGO-CREDITS.md) for the marks shipped with the skin.
