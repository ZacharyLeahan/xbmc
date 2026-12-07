# Game artwork on the original Xbox

The Games browser groups installations by title and original platform. Local posters, emulator media packs and profile artwork can supply a cover. The wall requests a smaller decode than the detail view so several rows fit in memory. Omega recognizes JPEG and PNG by their signatures, including PNG images with a JPG or TBN extension.

## Prepare or audit a library

Run the tools from a PC with Python 3. Image preparation and verification also require Pillow. FTP tools prompt for the password or read it from the XBOX_FTP_PASSWORD environment variable.

- Run `python xbox/tools/index-emulators.py HOST emulators.tsv` to index recognized installations and artwork. Inspect the output before copying it into the active profile. Back up a customized catalog before regenerating it.
- Run `python xbox/tools/index-cartridge-art.py HOST cartridge-art.tsv` to match installed media for the separate NES, SNES and Nintendo 64 libraries. The UTF-8 file accepts one installation path and one artwork path per line, separated by a tab. Both use Xbox drive paths. You can also add entries for native installations missing a poster. Copy the file into the profile and restart Omega.
- For CoinOPS NES collections, `prepare-nes-wall.py` accepts a CSV with columns `ROM` and `selected artwork`. Supply the ROM filename and absolute FTP path to its image. Upload the output folders `nes-wall` and `nes-covers` to the profile.
- Run `python xbox/tools/audit-emulator-art.py HOST /F/Kodi-Omega-Parity/portable_data/userdata report.csv`, adjusting the profile path for your installation. This read-only check downloads each distinct image once and reports its actual format and dimensions alongside every catalog entry. It returns a failure status for missing or unreadable artwork. Native games and the separate cartridge libraries have independent indexes.

### Arcade and Sega 32X launchers

The Arcade collection groups several launchers. A title available exclusively through the recognized MAMEoXtras 2026 route can show the MAME badge. A title shared with CoinOPS keeps one cover and identifies MAMEoXtras in the version chooser. Both cases were checked on a physical Xbox. [Arcade badge change](https://github.com/ZacharyLeahan/xbmc/pull/7)

For Sega 32X, the indexer recognizes a tested CoinOPS Sega core by its SHA-256 fingerprint. It sends the cartridge archive path to that core through `game.txt` when the path fits the core's limit. Other core builds retain their existing route. If an older catalog still sends *Primal Rage* to the front end, back it up, rerun the indexer and carry forward any custom artwork or preview paths before installing the updated catalog. The 32X version reached character selection and a fight from the Games wall on a physical Xbox. [32X launch fix](https://github.com/ZacharyLeahan/xbmc/pull/8)

For Master System cartridges, the indexer also recognizes the tested CoinOPS `SMScore.xbe` build. On a physical Xbox, launching *Alex Kidd in Miracle World* through the front end produced an initialization error. Launching the same archive from the Games wall through this core reached gameplay. The indexer keeps the existing route for other core builds and paths too long for the core.

For homebrew or prototypes without published covers, a title screen from the exact build makes a useful alternative. Game covers, screenshots and personal catalogs stay in the user profile. See the [platform logo credits](GAME-LOGO-CREDITS.md) for the marks shipped with the skin.
