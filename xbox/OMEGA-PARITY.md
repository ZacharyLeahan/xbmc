# Original Xbox compared with Windows Kodi 21.3 Omega

The desktop reference is stock Windows Kodi 21.3 with Estuary. The Xbox uses the same upstream source tree, an Xbox-specific player and a copied movie library. The comparison follows one movie from its poster to the first picture after Resume. [Upstream release source](https://github.com/xbmc/xbmc/tree/21.3-Omega)

✅ Covered · 🟡 Partial · ⛔ Blocked by an observed failure · ⬜ Open · 🔍 Unverified · ➕ Fork addition relative to the reviewed reference. Status applies to the named workflow on this fork. Each row identifies the evidence or the check still needed.

## What this fork adds beyond stock Windows Kodi 21.3

| Status | Addition | Reference and evidence |
| --- | --- | --- |
| **➕ Fork addition** | Launch original Xbox games and ports from Estuary | The Games wall launches installed XBE files on the original console and can group a native port and an emulated version under one cover. Stock Windows Omega provides its own game subsystem. The original-Xbox executable launcher is part of this fork. [Windows reference](https://github.com/xbmc/xbmc/tree/21.3-Omega/xbmc/games) · [Xbox launcher](port/xbmc/programs/GUIWindowPrograms.cpp) |
| **➕ Fork addition** | Transfer files to Xbox drives while Kodi is running | The fork ships an opt-in incoming FTP server. Physical tests covered uploads, renames and resumed downloads beyond 2 GiB. [Upstream network services](https://github.com/xbmc/xbmc/tree/21.3-Omega/xbmc/network) · [Xbox FTP server](xodk/application/ftp/ftp_server.cpp) |

## Menu navigation

✅ **Controller navigation sounds.** The Xbox reads the action bindings and WAV files from Team Kodi’s [default Omega sound pack](https://github.com/xbmc/xbmc/tree/21.3-Omega/addons/resource.uisounds.kodi). Six alternating Down and Up presses on a retail Xbox produced six cursor sounds in a Cam Link HDMI audio capture. Window transitions and sound settings during movie playback still need a hardware check.

## Movies

| Status | Windows Omega workflow | Original Xbox result | Confidence and next check |
| --- | --- | --- | --- |
| **✅ Covered** | Movies → Titles | Both systems displayed the same *Ex Machina* poster, plot and selected row. Windows was captured at 1920×1080 and the physical Xbox at 1280×720, 60 Hz. At matched display proportions the poster geometry and column edges lined up. | Physical comparison. The profiles contained 12 and 13 titles respectively. Reload Estuary after changing desktop resolution before comparing layout. |
| **✅ Covered** | Browse movies by genre | The physical Xbox's Science Fiction list included *Ender’s Game* and *Ex Machina*. Genre browsing and the title list are accessible with a controller. | This verifies a populated genre. Exhaustive parity with desktop advanced filter combinations remains open. |
| **✅ Covered** | Play a local movie with sound | *Ex Machina* resumed and played with stereo HDMI audio on the physical HD build. | The local library uses console-targeted encodes. Upstream desktop codec and disc support extends beyond the Xbox build. [Xbox encoding guide](BLURAY-ENCODING.md) |
| **🟡 Partial** | Seek, stop and resume | The Xbox player saves a precise library bookmark. In three 64 MiB xemu trials late in a feature, the first drawn frame landed 4, 26 and 7 ms after the saved position. | Those are emulator measurements. The physical resume prompt and playback were observed, but equivalent landing precision on the HD build is still unmeasured. |
| **⛔ Blocked** | Return to browsing | The first retail HD test went black during the transition from playback back to browsing. With two display buffers, a 64 MiB xemu guest stopped a movie and reopened Movies → Titles. | Retail retest remains open. The trigger for the black screen is unresolved. HD menus remain opt-in and the SD build is available. |
| **🟡 Partial** | Choose subtitles | The Xbox port discovers adjacent SubRip files and offers track selection and timing adjustment. | Broad desktop subtitle-format parity and a matched Windows/Xbox rendering test remain open. |

HD menu resolution describes the user interface and HDMI output. The decoder still processes the encoded movie dimensions. Xbox menu preferences hide unused home entries while keeping the underlying Estuary views available. See [Xbox build and settings](README.md) and [Redux dashboard features](REDUX-PARITY.md).

## Games and Estuary

The mixed Games browser is an Xbox dashboard feature. Its retail results establish what works on the console. A matched Windows Games test using the same artwork and layout remains open.

| Status | Comparison | Evidence |
| --- | --- | --- |
| **✅ Covered on Xbox** | Cover wall and list browsing with a controller | A retail Xbox opened All Games and all 28 platform collections, including an Arcade wall with 2,175 grouped titles. The wall and detail view request different image sizes. [Games artwork guide](GAMES-ARTWORK.md) |
| **🔍 Unverified against Windows** | Games cover sharpness, scrolling and preview responsiveness at matched proportions | The matched Windows/Xbox layout check above used Movies → Titles. Games needs its own captures and timings before claiming desktop parity. |

The Xbox-specific Games wall in [PR #10](https://github.com/ZacharyLeahan/xbmc/pull/10) imports Emustation libraries and remembers the selected emulator. The December 7 test confirmed that preference after restarting the physical Xbox. The Windows comparison above covers Estuary and the movie library; the [Redux dashboard comparison](REDUX-PARITY.md) tracks Xbox emulator launches.

Compare the original NXDK port’s [roadmap and open issues](KODI4XBOX-PARITY.md).
