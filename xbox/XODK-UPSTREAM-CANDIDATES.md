# XODK upstream candidates

Kodi's hardware-tested baseline is XODK v0.1.11. The latest release checked on 2026-12-10 was v0.1.13. Recheck the release and open issues before picking an item. [SDK pins](https://github.com/ZacharyLeahan/xbmc-nxdk#xbox-sdk-revisions) · [XODK releases](https://github.com/kooscode/xodk/releases)

## 1. Fix incomplete memory release across kernel reservations

**Stock XODK failed on a physical 128 MiB Xbox and in xemu. The Kodi workaround passed on both.** This belongs to XODK's C runtime. Its heap can combine adjacent mappings. The old `munmap` tries to release the reservation at the starting address and can report success without accounting for the requested length. This can leave another reservation allocated or release too much on a partial request. NXDK's PDCLib allocator has a separate release implementation. [XODK runtime at v0.1.13](https://github.com/kooscode/xodk/blob/v0.1.13/src/runtime/c/memory_mapping.cpp) · [Kodi fix and parity results](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/23)

| Evidence | Result |
| --- | --- |
| Standalone XBE on XODK v0.1.11 in xemu | Stock failed the combined adjacent/partial-range test. The port fix passed. The probe checks page states with `VirtualQuery`, including a committed suffix outside the requested range. |
| Paired Kodi runs in xemu | After 30 movie stops, free RAM changed from 77,776 to 62,672 KiB with the original runtime and from 77,968 to 79,536 KiB with the fix. These figures measure the application workload. |
| Physical Xbox, v0.1.11 | Both range checks failed on stock and passed with the override. Both 30-stop playback runs ended with 71,752 KiB free. [Hardware measurements](tools/xodk-hardware/RESULTS.md) |
| Physical Xbox, v0.1.13 | The latest release also failed both range checks on stock and passed both with the override. Its runtime source matches v0.1.11. No matching issue or PR surfaced on 2026-12-10. [Page states](tools/xodk-hardware/mapping-checks.csv) |

**Next upstream step.** Propose the runtime correction and standalone regression to XODK with the physical page-state results. The playback measurements quantify the application workload separately.

**Recheck after an SDK update.** Build the standalone probe against matching SDK sources with `make -f xbox/xodk/Makefile CHECK=memory` and repeat with `USE_PORT_FIX=yes`. Run each title from a writable directory and retrieve `mapping-check.txt`. The probe reports the partial and cross-reservation cases independently. Keep the override until a released SDK passes the range checks and the repeated-playback comparison. [Probe](xodk/check-memory-mapping.cpp) · [Build recipe](xodk/Makefile)

## Remaining queue

| Priority | Candidate and status | Proposed change and evidence needed |
| --- | --- | --- |
| 2 | **128 MiB packaging verified on hardware.** Upstream Make and Kodi’s CMake packaging can both use XODK’s released CXBE option. | Both enabled probes had 127 MiB available at startup. The default-limit control had 63 MiB available on the same console. Kodi now passes `-LIMIT64MB:no` at packaging time. [XODK #3](https://github.com/kooscode/xodk/issues/3) · [Measurements and reproduction](tools/xodk-hardware/RESULTS.md) · [Packaging](xodk/application/build.sh) |
| 3 | **CMake with the public SDK works for a minimal C++ title.** [Tested toolchain](xodk/tests/ram/release-toolchain.cmake) | The v0.1.13 compiler and linker wrappers built the RAM probe without an XODK source checkout. It booted on the upgraded Xbox. A small example and reusable packaging step are candidates for upstream discussion. [Build inputs and hardware result](tools/xodk-hardware/RESULTS.md#cmake-with-an-extracted-release) |
| 4 | **Allow caller-supplied input for MPEG program streams. Integration proposal; no matching upstream issue identified.** [Upstream demuxer](https://github.com/kooscode/xodk/blob/v0.1.12/src/media/video/program_stream.cpp) · [local file adapter](port/lib/xodk-video/media/video/program_stream.cpp) | The upstream demuxer opens a path with `std::fopen`; the local copy reads through the application's file interface. Try a small reader interface for the I/O operations the demuxer actually uses, preserving the existing path-based entry point. Feed the same program stream through both implementations and compare packet contents, timestamps, seek behavior and EOF. The v0.1.12 texture and audio-clock APIs already address other parts of player integration. [Release notes](https://github.com/kooscode/xodk/releases/tag/v0.1.12) |

## Virtual network interface integration

The working Chorus2 tunnel uses raw lwIP headers and the TCP/IP core lock to add and remove a WireGuard interface. A small XODK sample or supported SDK interface could remove that dependency on the SDK source tree. First reproduce attach, receive, reply and detach using only installed SDK headers, then verify the physical Ethernet interface still serves LAN traffic. Keep phone enrollment and Kodi settings in the application. [Hardware evidence](OMEGA-PARITY.md#chorus2-over-tailscale)

## Contribution and release history

| Date or release | What happened | Relevance on a future upgrade |
| --- | --- | --- |
| 2026-12-03 | Our [PR #1](https://github.com/kooscode/xodk/pull/1) merged. It ships picolibc’s x86 floating-point environment header so callers see the rounding modes and environment type used by the runtime. The published regression evidence covered xemu. | Reuse the PR’s rounding-mode test when checking packaged headers. |
| v0.1.8 | Upstream fixed disc-file discovery and handling of filenames containing a colon. [Issue #2](https://github.com/kooscode/xodk/issues/2) | Check old packaging workarounds against the released disc-file rule. |
| v0.1.10 | Upstream added the 128 MiB title option and clarified resize failure reporting. With the GPU running, the documented resize sequence destroys the renderer, resizes, then recreates it. [Memory issue #3](https://github.com/kooscode/xodk/issues/3) · [Resize issue #4](https://github.com/kooscode/xodk/issues/4) | Verify the XBE flag and renderer lifecycle separately. |
| v0.1.11 | Upstream fixed drawing outside the viewport. [Viewport issue #5](https://github.com/kooscode/xodk/issues/5) | Use a clipped test scene if a similar symptom recurs. |
| v0.1.12 | Upstream added drawing video into a caller-owned texture, sound and clock access during frame-by-frame decode, and a triple-buffer presentation fix. [Release](https://github.com/kooscode/xodk/releases/tag/v0.1.12) | Test these APIs on the same clip and display mode before proposing more video integration work. |
| v0.1.13 | Upstream ships compressed DDS uploads, per-pass GPU timing, additional APU controls and a virtual controller. [Release](https://github.com/kooscode/xodk/releases/tag/v0.1.13) | Try the shipped APIs on a matching build before proposing equivalents. Kodi cover preloading and HTTP movie transport remain application work. |

When a candidate moves, append the date, upstream issue or PR, SDK revision tested, and observed result. Record upstream release and downstream adoption separately so a shipped fix stays visible until the local workaround can be removed.
