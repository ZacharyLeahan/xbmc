# Xbox port licenses and credits

The Kodi application, including the combined original Xbox player, is distributed under GPL-2.0-or-later. The fork welcomes commercial and noncommercial reuse under the applicable licenses. For new, independently authored Xbox tools or components, this project prefers MIT when the contributor owns the rights and explicitly marks the file. The standalone [artwork audit tool](tools/audit-emulator-art.py) is one example. Keep its copyright and permission notice when redistributing it. [Kodi license](../LICENSE.md) · [MIT terms](../LICENSES/MIT)

## Dashboard and Xbox-specific sources

Voice search runs Google's [FLAN-T5-small](https://huggingface.co/google/flan-t5-small) in the browser using [Xenova's quantized ONNX conversion](https://huggingface.co/Xenova/flan-t5-small), [Transformers.js](https://github.com/huggingface/transformers.js) and Microsoft's [ONNX Runtime](https://github.com/microsoft/onnxruntime). The XODK package includes the Apache-2.0 and MIT license texts alongside the browser model and runtime.

| Source | Use here | License or usage terms |
| --- | --- | --- |
| Team Kodi, XBMC Foundation and contributors | Omega application and the Estuary interface | [GPL-2.0-or-later and component notices](https://github.com/xbmc/xbmc/tree/21.3-Omega/LICENSES). [Estuary’s manifest](../addons/skin.estuary/addon.xml) lists CC BY-SA 4.0 and GNU GPL v2. Bundled dependencies and assets retain their own notices. |
| Nikola Antonić and the Kodi4Xbox contributors | Original NXDK port, including work carried through Zach’s earlier playback fork | Both repositories refer to Kodi’s license terms, GPL-2.0-or-later for the application. [Kodi4Xbox notice](https://github.com/xbmc4xbox/kodi4xbox/blob/HEAD/LICENSE.md) · [Earlier fork notice](https://github.com/ZacharyLeahan/kodi4xbox/blob/HEAD/LICENSE.md) |
| Antonic901’s XBMC4Xbox Redux and Team Assembly | Dashboard and launcher behavior, video encoder detection and fan duty readback. Team Assembly’s XKHDD was the reference for the Xbox ATA request layout. | Redux adopts [Kodi’s license terms](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/LICENSE.md). [XKHDD’s own header](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/platform/xbox/XKHDD.cpp) specifies GPL-2.0-or-later. |
| Darkone83’s XbDiag | Presentation reference for disk identity and security state | [MIT](https://github.com/Darkone83/XbDiag/blob/main/LICENSE) with [project and third-party notices](https://github.com/Darkone83/XbDiag/blob/main/NOTICE). |
| Rocky5’s XBMC4Gamers and XBMC-Emustation | Games browsing reference and compatibility with Emustation lists and launch conventions | Both publish the GNU GPL version 3. These references describe behavior and formats. Check individual file and asset notices before importing content. [XBMC4Gamers license](https://github.com/Rocky5/XBMC4Gamers/blob/master/LICENSE) · [XBMC-Emustation license](https://github.com/Rocky5/XBMC-Emustation/blob/master/LICENSE) |
| HVR88’s Monochrome Gaming Logos | Shipped, cropped and resized platform marks | The collection provides a usage disclaimer and requests attribution. Individual marks retain their owners’ rights. See the [pinned usage notice and per-image credits](GAME-LOGO-CREDITS.md). [Pegasus Frontend (GPL-3.0-or-later)](https://github.com/mmatyas/pegasus-frontend) and [GameOS](https://github.com/PlayingKarrde/gameOS/blob/master/LICENSE) are credited as the collection’s original context. GameOS’s GPL v3 license covers its software. |

## SDKs, playback and tools

| Source | Use here | License or usage terms |
| --- | --- | --- |
| XboxDev/nxdk and the xbmc4xbox/nxdk runtime fork | Xbox SDK and runtime patches | Component-specific. Examples include MIT for OpenXDK/pbkit, modified BSD for lwIP and CC0 for PDCLib. Preserve file notices and submodule licenses. [Pinned NXDK notices](https://github.com/XboxDev/nxdk/tree/848bc0e9b4cfbc07905b95acd63d7a08f82f89dc/LICENSES) · [Runtime patch provenance](port/tools/nxdk/README.md) |
| xbmc4xbox/nxdk-libcxx and nxdk-pdclib | C++ clock and C library patches | [libc++ license at the patch revision](https://github.com/xbmc4xbox/nxdk-libcxx/blob/87c2941b84a7a67d32d8d272998e76aa3a862c54/LICENSE.TXT) includes Apache-2.0 WITH LLVM-exception and legacy notices. [PDCLib at the patch revision](https://github.com/xbmc4xbox/nxdk-pdclib/blob/06690c033f4472cad81de9cfd1edde47bae77f11/COPYING.CC0) carries the CC0-1.0 dedication. The SDL2 audio patch carried from the Slime Volley port changes SDL code covered by the [zlib license](https://github.com/libsdl-org/SDL/blob/SDL2/LICENSE.txt). |
| Koos and XODK contributors, Dominic Szablewski | Primary SDK, FTP implementation, MPEG-2 playback and the [memory mapping integration](port/xbmc/platform/xbox/XodkMemoryMapping.cpp) | [XODK v0.1.11 root MIT notice](https://github.com/kooscode/xodk/blob/v0.1.11/LICENSE) and [component licenses](https://github.com/kooscode/xodk/tree/v0.1.11/LICENSES). The separate [vendored PL_MPEG decoder](port/lib/pl_mpeg/README.md) is MIT and credits Dominic Szablewski. Keep the notices in the [ported decoder](port/lib/xodk-video) and [FTP files](xodk/application/ftp). |
| XbFoundry/xbdk and FFmpeg | Build-recipe reference and media decoding | xbdk has [component-specific licenses](https://github.com/XbFoundry/xbdk/tree/master/LICENSES). FFmpeg defaults to LGPL-2.1-or-later, with terms depending on the components enabled in a build. [FFmpeg licensing and configure options](https://ffmpeg.org/legal.html) |
| Project Nayuki | QR encoding for the Chorus2 LAN address | MIT. The [vendored C encoder](xodk/application/web/qrcodegen) retains the [upstream copyright and permission notice](https://github.com/nayuki/QR-Code-generator/tree/9a217d443937f60cc56c1458c39a211d7f2d3af5/c). |
| GNU FriBidi | Bundled text layout dependency | [LGPL-2.1-or-later](port/lib/fribidi/README.md#license). Other dependencies inherited from Omega are covered by [Kodi’s license inventory](../LICENSES/README.md) and their individual notices. |
| Libretro thumbnails and MAME 2003-Plus | Optional artwork downloads and arcade metadata lookup in the artwork preparation script | Check the rights to each image before redistributing it. The thumbnail collections include third-party cover art and screenshots. The arcade project documents component and legacy MAME terms, including noncommercial restrictions. [Thumbnail collections](https://github.com/libretro-thumbnails/libretro-thumbnails) · [MAME 2003-Plus notices](https://github.com/libretro/mame2003-plus-libretro/blob/master/LICENSE.md) |

When crediting another project, record which files, assets or behavior were used, the source revision when available, and the license of the material used. Keep copyright, license and attribution notices with redistributed files.

## System information source audit

| Reference revision | What the port used or checked | Terms |
| --- | --- | --- |
| [LithiumX Xbox platform code](https://github.com/Ryzee119/LithiumX/blob/cbea933/src/platform/xbox/platform.c) | Cross-check for factory serial, region and kernel exports. Omega queries its own SDK directly. | MIT |
| [PrometheOS System Info](https://github.com/Team-Resurgent/PrometheOS-Firmware/blob/fff36b2/PrometheOSXbe/PrometheOSXbe/Scenes/systemInfoScene.cpp) | Reference for grouping hardware identity, game and TV region, and configured Dolby Digital/DTS flags. | [Root GPL v3](https://github.com/Team-Resurgent/PrometheOS-Firmware/blob/fff36b2/LICENSE.md) and [separate GPL v2 notice](https://github.com/Team-Resurgent/PrometheOS-Firmware/blob/fff36b2/LICENSE-GPLv2.md). Consult component notices. |
| [MakeMHz XboxHD+ app](https://github.com/MakeMHz/xbox-hd-plus-app/blob/24b0d3c/src/Version.cpp) | Reference for the SMBus firmware triplet. This fork uses independent checked reads and distinguishes all-zero replies from confirmed versions. | [GPL v2](https://github.com/MakeMHz/xbox-hd-plus-app/tree/24b0d3c) |
| [XbDiag drive diagnostics](https://github.com/Darkone83/XbDiag/blob/fcb3ea8/src/XbDiag/HddInfo.cpp) | Reference for drive rotation, transfer mode and mounted-volume details. | MIT with upstream notices |
| [XBMC4Xbox Redux](https://github.com/antonic901/xbmc4xbox-redux/blob/8d587df1f0df297c991e298893198197a4cf5c1e/xbmc/utils/SystemInfo.cpp) | Serial decoding, encoder detection and original dashboard labels. | GPL-2.0-or-later |
| [XBMC4Gamers](https://github.com/Rocky5/XBMC4Gamers/tree/f99d9de) and [XBMC-Emustation](https://github.com/Rocky5/XBMC-Emustation/tree/7d8606a) | Compared their System Information skins with the Estuary panel. | Each publishes GPL v3 |
| [NevolutionX](https://github.com/dracc/NevolutionX/tree/dd90919) | Additional NXDK dashboard reviewed for comparison. | MIT |
| [XODK console settings](https://github.com/kooscode/xodk/blob/v0.1.11/src/console/settings/settings.cpp) and [XboxDevWiki](https://xboxdevwiki.net/Xbox_Manufacturing_Process) | Settings field meanings and retail serial structure. | XODK component SPDX notices apply. Wiki used as a factual reference. |
| [XbFoundry Xbox MCP sample](https://github.com/XbFoundry/xbdk/blob/ff78958951abb7f3b6a5a1fa288f2c66c892fc71/samples/mcp/http.cpp) | Request nesting limit in `xodk/application/web/McpDepth.h`. | [MIT](https://github.com/XbFoundry/xbdk/blob/ff78958951abb7f3b6a5a1fa288f2c66c892fc71/LICENSES/MIT.txt) |

## Remote browser access

| Project | Contribution |
| --- | --- |
| [Chorus2](https://github.com/xbmc/chorus2) | Jez500 and Team Kodi’s browser interface, distributed with Kodi Omega. |
| [MicroLink](https://github.com/CamM2325/microlink/tree/ebfd26ac770422f84492756efc298a11363d0f30) and [WireGuard for lwIP](https://github.com/smartalock/wireguard-lwip) | Cameron Malone’s embedded Tailscale control, NaCl and packet-filter code, and Daniel Hope’s WireGuard network interface with MicroLink’s relay adaptations. [MicroLink MIT license](https://github.com/CamM2325/microlink/blob/ebfd26ac770422f84492756efc298a11363d0f30/LICENSE) · [WireGuard BSD notice](https://github.com/CamM2325/microlink/blob/ebfd26ac770422f84492756efc298a11363d0f30/components/microlink/components/wireguard_lwip/LICENSE) |
| [XODK](https://github.com/kooscode/xodk), [lwIP](https://github.com/lwip-tcpip/lwip), [XODK’s lwIP fork](https://github.com/kooscode/lwip), [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) | Console sockets, the virtual IPv4 interface and certificate-verified TLS connections to coordination and relay servers. |
| [yyjson](https://github.com/ibireme/yyjson) and [cJSON](https://github.com/DaveGamble/cJSON/tree/c859b25da02955fef659d658b8f324b5cde87be3) | XODK’s JSON interface reads registration and peer updates. MicroLink’s access-rule parser consumes cJSON. |
| [Project Nayuki](https://github.com/nayuki/QR-Code-generator) and [libspng](https://github.com/randy408/libspng) | Encode the approval and Chorus2 URLs as QR codes and write PNGs for Estuary. |
| [Tailscale](https://github.com/tailscale/tailscale) | Protocol reference and official Go test client used to verify remote access. |


## Local music playback

The Xbox MP3 player uses David Reid’s [dr_mp3](https://github.com/mackron/dr_libs/blob/dfbebc36e7a17a0f9511798c1bd77d96f0e74413/dr_mp3.h), which offers the Unlicense or MIT No Attribution (MIT-0). The bundled minimp3 decoder carries a CC0 dedication. The [vendored header](port/lib/dr_mp3.h) contains both notices.
