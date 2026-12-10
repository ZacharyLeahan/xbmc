# XODK upstream candidates

Kodi's hardware-tested baseline is XODK v0.1.11. The latest release at this review was v0.1.13. Recheck the release and open issues before picking an item. [SDK pins](https://github.com/ZacharyLeahan/xbmc-nxdk#xbox-sdk-revisions) · [XODK releases](https://github.com/kooscode/xodk/releases)

## 1. Fix incomplete memory release across kernel reservations

**Reproduced in xemu · physical Xbox pending · local workaround merged in Kodi PR #23.** This belongs to XODK's C runtime. Its heap can combine adjacent mappings. The old `munmap` tries to release the reservation at the starting address and can report success without accounting for the requested length. This can leave another reservation allocated or release too much on a partial request. NXDK's PDCLib allocator has a separate release implementation. [XODK runtime at v0.1.13](https://github.com/kooscode/xodk/blob/v0.1.13/src/runtime/c/memory_mapping.cpp) · [Kodi fix and parity results](https://github.com/ZacharyLeahan/xbmc-nxdk/pull/23)

| Evidence | Result |
| --- | --- |
| Standalone XBE on XODK v0.1.11 in xemu | Stock failed the combined adjacent/partial-range test. The port fix passed. The probe checks page states with `VirtualQuery`, including a committed suffix outside the requested range. |
| Paired Kodi runs in xemu | After 30 movie stops, free RAM changed from 77,776 to 62,672 KiB with the original runtime and from 77,968 to 79,536 KiB with the fix. These figures measure the application workload. |
| Later source review | v0.1.13 contains the same affected runtime source. The behavior tests used v0.1.11. No matching issue or PR surfaced in the XODK tracker search for `munmap` at review. |

**Next agent run**

1. Compare the latest upstream runtime with the version above and check the tracker for an existing fix. Set `XODK_SDK` and `XODK_SOURCE` to matching versions. From the Omega repo root build the stock probe with `make -f xbox/xodk/Makefile CHECK=memory`, then the comparison with `make -f xbox/xodk/Makefile CHECK=memory USE_PORT_FIX=yes`. [Probe source](https://github.com/ZacharyLeahan/xbmc-nxdk/blob/9bd11bb7d8/xbox/xodk/check-memory-mapping.cpp) · [Probe build](https://github.com/ZacharyLeahan/xbmc-nxdk/blob/9bd11bb7d8/xbox/xodk/Makefile)
2. Run both XBEs from writable title directories on the same original Xbox. Save each `mapping-check.txt`, SDK revision, XBE hash and console RAM size. Record each subcase separately if stock fails early: the current probe short-circuits on the first failure. Check the untouched suffix as well as the freed pages.
3. Repeat the same 30 movie starts/stops on both builds after a fresh boot, holding movie order and menu resolution constant. Record free RAM after each stop and verify the next movie has moving picture and sound.
4. If stock reproduces on hardware and the fix passes, send Koos and contributors a small runtime patch and the standalone regression. Include the Kodi figures as supporting evidence. Once a released SDK passes both tests without Kodi's override, update the pin and remove the source-hash-gated workaround. [Port integration](https://github.com/ZacharyLeahan/xbmc-nxdk/blob/9bd11bb7d8/xbox/port/CMakeLists.txt)

## Remaining queue

| Priority | Candidate and status | Proposed change and evidence needed |
| --- | --- | --- |
| 2 | **Use the released 128 MiB build option from CMake. Upstream Make support shipped; downstream adoption to verify.** [XODK #3](https://github.com/kooscode/xodk/issues/3) · [application packaging script](https://github.com/ZacharyLeahan/xbmc-nxdk/blob/35094e68add5b0a32b2fca39312a14f85a4338c3/xbox/xodk/application/build.sh) | Upstream exposes `XODK_MEMORY_128MB := yes`. Our CMake build invokes `cxbe` directly and post-processes the XBE. Build a minimal title through upstream Make and through CMake, compare the relevant XBE header flag, then verify both on upgraded hardware. If CMake can already request the same setting, adopt it downstream and retain any unrelated packaging work. A missing reusable interface would be a concrete example for the next item. |
| 3 | **Provide a supported CMake path from source to XBE. Proposal; no matching upstream PR identified.** [Downstream toolchain](https://github.com/ZacharyLeahan/xbmc-nxdk/blob/35094e68add5b0a32b2fca39312a14f85a4338c3/xbox/xodk/application/toolchain.cmake) · [upstream Make toolchain](https://github.com/kooscode/xodk/blob/v0.1.12/make/toolchain.mk) | Our build specifies target flags, runtime include paths, and linker settings itself, and requires a matching source checkout. Start with a tiny C++ executable built against an extracted release, record precisely which public headers or packaging steps it needs, then propose the smallest toolchain file and example that boot. Check with the maintainer which headers are intended to be public before suggesting packaging changes. |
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
