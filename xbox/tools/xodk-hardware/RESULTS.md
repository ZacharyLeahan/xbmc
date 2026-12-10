# XODK physical Xbox checks

Tested on a 128 MiB original Xbox on 2026-12-10. Kodi used XODK v0.1.11 (`384362be`). The playback comparison used the same application objects, SDK archives, media, display mode and settings. The stock link omitted the single object that overrides the SDK’s memory-release function. Both XBEs used the same packaging tools. The console ran the tests from a separate writable title directory.

## Memory-release contract

The probe obtains two adjacent reservations owned by the title. Each case starts with fresh pages and queries their state after the release. On stock v0.1.11 and v0.1.13 both calls reported success. Releasing one page discarded the committed suffix in the same reservation. Releasing the first reservation and one page of the second left that page committed. With Kodi’s override, both cases passed on each SDK. The v0.1.13 tests used the published release archives and matching source at `153825f1`. [Page states for all eight cases](mapping-checks.csv) [Probe source](../../xodk/check-memory-mapping.cpp) · [XBE and fixture hashes](sha256.csv)

## Repeated movie stops

Both runs started from a fresh title launch and a fresh Kodi profile. The 720×480, 60 Hz menu played two local stereo AVI fixtures in the order A, B, A ten times. Each start was scheduled 15 seconds after the previous one, with Stop scheduled after 10 seconds. Free RAM was sampled inside the player’s close path. The table compares the first and last stops in one run per build.

| v0.1.11 runtime | First stop (KiB) | Last stop (KiB) | Change (KiB) | Lowest (KiB) |
| --- | ---: | ---: | ---: | ---: |
| Stock | 72,136 | 71,752 | −384 | 71,748 |
| Kodi override | 72,140 | 71,752 | −388 | 71,752 |

All 60 starts logged presented frames and audio samples, with zero underruns at the logged checkpoints. HDMI capture confirmed moving picture and sound in 29 playback intervals per arm. Capture began after playback testing started and was restarted after a capture-device interruption on the fixed arm. Both builds ended with the same available RAM. The larger memory difference seen in xemu did not recur in this hardware run. [All 60 stops](playback-memory.csv)

## Available RAM at startup

| Minimal title | XBE initialization flags | Installed bytes | Available bytes |
| --- | ---: | ---: | ---: |
| Upstream Make, 128 MiB enabled | `0x00000001` | 134,217,728 | 133,169,152 |
| Kodi CMake toolchain, 128 MiB enabled | `0x00000001` | 134,217,728 | 133,173,248 |
| Same CMake executable, default limit | `0x00000005` | 134,217,728 | 66,195,456 |

The installed-memory counter reports 128 MiB in all three runs. Clearing the limit gave the two enabled titles about 64 MiB more available RAM. Packaging the full Kodi executable with the SDK flag also produced the same initialization flags and identical contents for all six sections as the previous post-processing step.

To repeat, build the [probe](../../xodk/tests/ram/ram.cpp) with `make -f xbox/xodk/Makefile CHECK=ram` and a matching XODK installation. For the CMake arm, configure [the same probe](../../xodk/tests/ram/CMakeLists.txt) with [Kodi’s toolchain](../../xodk/application/toolchain.cmake), then follow [Kodi’s packaging steps](../../xodk/application/build.sh). Package the same stripped executable a second time with the CXBE flag omitted to generate the control. Launch each from its own writable title directory and retrieve `ram-result.txt`.

## CMake with an extracted release

A second CMake probe built against the installed v0.1.13 SDK with `XODK_SOURCE` unset. It used the SDK’s `xodk-c++` and `xodk-link` wrappers, LLVM’s archiver, and the public `<xodk/runtime/memory.hpp>` and `<cstdio>` headers. The resulting title booted and reported 133,169,152 bytes available. This covers one small C++ title. Kodi still uses private runtime and networking headers.

To repeat, set `XODK_SDK` to the extracted SDK and `XODK_LLVM` to LLVM 21, and put LLVM’s tools on PATH. Configure the [sample](../../xodk/tests/ram/CMakeLists.txt) with the [release-only toolchain](../../xodk/tests/ram/release-toolchain.cmake). After linking, run the kernel import check, compact unwind tables, strip debug info and invoke CXBE with `-LIMIT64MB:no`. On the Windows test host the SDK shell wrappers ran under MSYS2 and CXBE was built from the XODK source shipped for the host tool.

## MPEG program stream input

A physical 128 MiB Xbox running Kodi on XODK v0.1.11 played the same generated 24-second MPEG-2 program stream (320×180, 24 fps, stereo MP2) from disk and from a LAN HTTP server through a local `.strm` file. Both runs sought to 65%, then back to 15%, and reached natural EOF. The HTTP server recorded byte-range requests in both directions.

| Source | Frames presented across seeks | Audio gaps | Skipped uploads |
| --- | ---: | ---: | ---: |
| Disk | 696 | 0 | 0 |
| HTTP | 694 | 0 | 0 |

On the host, the fork and the stock v0.1.13 path reader produced identical elementary-stream bytes and picture timestamps through EOF, including after seeking to 15 s, back to 3 s and back to the start. The first pass contained 576 pictures. Both readers landed at 14.791667 s and 2.791667 s for the two nonzero seeks. The [regression test](../../port/tests/playback/program_stream.cpp) also splits the opening header across reads and checks fragmented input against the path reader.

## Virtual interface and Ethernet

Build the [probe](../../xodk/check-virtual-interface.cpp) with `make -f xbox/xodk/Makefile CHECK=netif` and the matching v0.1.11 source and SDK. Launch it from a writable directory. From the LAN, request `/before`, `/during` and `/after` on the Xbox's TCP port 18469 in that order. Each returned HTTP 200 with its phase name. The title also checked an IPv4 echo reply through the test interface, verified its removal, and checked that the original default interface remained selected. All six checks in `net-result.txt` passed.

The v0.1.13 public-header build stopped at the missing `lwip/netif.h`. The hardware result covers the source-backed interface lifecycle. Phone enrollment and the full tunnel have [separate coverage](../../OMEGA-PARITY.md#chorus2-over-tailscale).
