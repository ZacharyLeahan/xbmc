# Original Xbox dashboard features

XBMC4Xbox Redux is the reference for using the console from the couch. Retail testing covers copying a game over FTP, finding it through a title filter, launching it, and returning to Redux with FTP connected. Earlier tests include [the 32X launch fix](https://github.com/ZacharyLeahan/xbmc/pull/8). The emulator rows also include physical Xbox tests of [PR #10](https://github.com/ZacharyLeahan/xbmc/pull/10) on December 7, 2026. A physical test used a separate application folder and a copy of the library. The existing dashboard remained the boot dashboard. [Redux source at the comparison revision](https://github.com/antonic901/xbmc4xbox-redux/tree/8d587df1f0df297c991e298893198197a4cf5c1e)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

## What this fork adds beyond XBMC4Xbox Redux

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Import an existing Emustation game list | Redux already remembers the emulator selected for a ROM. Its automatic lookup checks four system and extension mappings. Omega additionally reads the executable and ROM pair from Emustation’s generated lists. The earlier scan imported 10,945 Emustation entries across 23 systems. On the same Xbox, two subsequent N64 scans independently resolved the same 197 entries against installed standalone ROMs. The Airboarder EU selection launched after a restart. The other 196 entries have catalog evidence only. [Launch rules and credits](GAMES-ARTWORK.md#importing-an-existing-xbmc-emustation-library)
