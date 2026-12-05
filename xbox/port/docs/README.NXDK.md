# Original Xbox Build Guide

Kodi stays on the **21.3 Omega** baseline. The toolchain uses current upstream
NXDK pinned to `119ab2f7b04a92a8ac4f4f35e61e0901224656a1` (2026-09-30), plus
recorded exception/RTTI and C/C++ library compatibility patches. See
[toolchain provenance and runtime limitations](../tools/nxdk/README.md).
Unpatched upstream NXDK disables C++ exceptions and cannot build this port.

Track platform limitations, local workarounds and possible upstream contributions
in the [NXDK improvement ledger](NXDK-IMPROVEMENT-LEDGER.md). Keep app development
on the recorded toolchain; update the ledger as diagnoses and tests change.

The current hardware target is a **128 MiB upgraded Xbox**. Packaging clears
CXBE's default 64 MiB memory-limit flag, and Kodi budgets against installed RAM.
SD output is the tested default while the 720p rendering issue is investigated.
See the [hardware test notes](XBOX-STARTUP-TEST.md) for current runtime results.

For an explicit dashboard return path, configure
`-DKODI_XBOX_DASHBOARD_PATH='E:\Dashboard\default.xbe'` (the verified path on
this rig). An empty value requests the system dashboard through NXDK.
Exit performs Kodi cleanup and environment teardown before launching it.
`Q:\exit.log` records the final teardown stages and selected target; the file
is cleared on startup so an older successful exit cannot mask a new failure.

The earlier normal UI build identified in the hardware notes passed SD navigation
and Exit using the explicit dashboard path, with diagnostics disabled. Current
local build directories may contain newer experiments; compare the recorded XBE
hash before reusing a bundle. The empty/system dashboard path, playback and HD
rendering remain unverified.

**Playback is experimental and deferred in [issue #2](https://github.com/ZacharyLeahan/kodi4xbox/issues/2). Pause currently freezes the console.**

## Initial native playback backend (in progress)

`CNXDKPlayer` connects the previously stubbed `PlayFile` and player factory to
local MPEG-1 program-stream video with optional MP2 stereo audio. Decoding runs
on a worker; pbGL uploads RGBA on the GUI thread; SDL feeds the Xbox AC97 output.
Video is limited to 720x576 by the backend, but full SD performance is not yet
validated. Start at 352 pixels wide. File I/O streams through decoder buffers;
the whole movie is not loaded into RAM. The audio queue is capped at one second.
Files must be seekable local drive paths; the player currently rejects files
larger than INT32_MAX. This does not prove all SDK file APIs have that limit.

This is not the missing Kodi FFmpeg VideoPlayer. AVI/MPEG-4/MP3 (including the
user's original Hook file), HEVC, MPEG-2/DVD, MKV, network streams,
subtitles, passthrough and seamless playlists remain unsupported. Upstream
pl_mpeg ignores packet PTS, so arbitrary-file A/V synchronization is not proven.
The dependency and MIT license are recorded in `lib/pl_mpeg/`.

For a compatible local copy (keep the original):

```sh
ffmpeg -i input.avi -vf 'scale=352:-2,setsar=1,fps=25' \
  -c:v mpeg1video -b:v 1000k -c:a mp2 -ar 48000 -ac 2 -b:a 192k \
  -f mpeg output.mpg
```

Host decoder checks, with an automatically generated six-second fixture:

```sh
bash tests/playback/run-host.sh
```

These exercise nonzero video/PCM, forward/backward seeking and EOF with address
and undefined-behavior sanitizers. They do not test Xbox rendering or audio DMA.
The RGBA upload correction eliminated the initial GPU texture-format halt.
Using Kodi file callbacks also fixed an early decoder EOF encountered with NXDK
stdio. A converted Hook excerpt now produces moving video and matching stereo
audio on the 128 MiB Xbox (captured audio correlation 0.9993 against the source).
The console subsequently froze during playback-control checks. Pause, seek,
stop, full-clip playback and playback shutdown are **not yet validated**. The
next diagnostic build adds pause/progress checkpoints and the existing
two-minute dashboard-return watchdog. See `XBOX-STARTUP-TEST.md` for evidence;
the playback candidate is not yet an accepted replacement for the prior UI build.

## FFmpeg H.264 playback on NXDK

Configure the same build with `-DKODI_XBOX_FFMPEG_PREFIX=/path/to/opt/xbfoundry/xbox`.
The prefix contains the Xbox-target FFmpeg libraries, headers and CMake package from
the [decode probe](../tests/xbdk-video/README.md). Kodi continues to use its pinned
NXDK toolchain. The player opens seekable local H.264 MP4 files up to 1280×720
with optional stereo AAC. It decodes on the CPU, queues audio through SDL and
uses the audio clock to schedule decoded pictures. The NV2A texture unit converts
packed YUY2 to RGB for limited-range BT.601 or unspecified colour metadata and
even image widths. A CPU conversion path handles the other inputs.

For a hardware run, set `-DKODI_XBOX_TEST_MOVIE=Q:/media/benchmark.mp4` and
put the clip in the package's `media` directory. This build starts playback on
launch and exits when playback ends or after 150 seconds. Leave the option empty
for interactive Kodi. The log reports source frames decoded, new pictures
submitted for drawing, media time, elapsed time and audio queue underruns.

## Prerequisites

Use Linux, macOS, or Linux through WSL, with a path without spaces. Install
Clang/LLVM **20 or newer**, lld, llvm-ar, llvm-ranlib, CMake 3.18+, make, Git,
Python 3, pkg-config, flex and bison. On Apple Silicon macOS, the build helper
selects Homebrew LLVM when installed; Apple's bundled clang is not sufficient.

## Prepare the SDK and build

From the Kodi checkout:

```sh
python3 scripts/bootstrap-nxdk.py
bash scripts/build-nxdk.sh
```

The SDK is isolated in ignored `.local/nxdk`; existing SDKs in other projects
are untouched. Bootstrap pins upstream and its submodules, applies the patches,
and records patch hashes. It refuses to overwrite an unrelated or incomplete
SDK. To retry a failed bootstrap, select a new `--directory` or deliberately
remove only that incomplete SDK.

The build helper builds NXDK libraries (including C++ and SDL2), host tools,
then Kodi. Set `JOBS=8` to change the default parallelism of four. Outputs are
`build/xbmc.exe`, `build/default.xbe`, `build/xiso/`, and `build/Kodi.iso`.
A successful link or XBE conversion is not a hardware/runtime test.

To use another prepared SDK:

```sh
export NXDK_DIR=/absolute/path/to/prepared/nxdk
bash scripts/build-nxdk.sh
```

Do not change SDK paths inside an existing CMake build directory; use a fresh
build directory when switching toolchains, e.g.
`KODI_BUILD_DIR="$PWD/build/new-sdk" bash scripts/build-nxdk.sh`.
For manual configuration after
building the SDK and its tools:

```sh
export NXDK_DIR="$PWD/.local/nxdk"
export PATH="$NXDK_DIR/bin:/opt/homebrew/opt/llvm/bin:$PATH"
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$NXDK_DIR/share/toolchain-nxdk.cmake" -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
```

To select this rig's dashboard in the existing tested build directory:

```sh
cmake -S . -B build/pinned '-DKODI_XBOX_DASHBOARD_PATH=E:\Dashboard\default.xbe'
cmake --build build/pinned --parallel 4
```

CMake checks both exception/RTTI compiler support and runtime symbol linking.
For on-console checks, build and run the separate
[runtime smoke executable](../tools/nxdk/README.md#runtime-scope).
Keep installation in an isolated E: folder until extended partition support
has been verified. Do not replace the main dashboard.

## Movies from an XBMC4Xbox Redux dashboard

The NXDK Estuary skin already has a Movies home item. Its shelves and Titles
view read the Kodi video library. A video source alone makes a folder browsable
under Videos → Files. The Xbox storage provider maps F: to partition 6.

For a fresh NXDK profile, bring over the Redux video source from the active
Redux profile's `sources.xml` and a **copy** of its `MyVideos107.db` into the
NXDK profile's `userdata/Database`. On first launch Kodi upgrades the copy to
`MyVideos131.db`. An existing version-131 database takes precedence. Preserve
an existing library before changing profiles. The tested configuration uses
`F:\Movies\` in both profiles, so both players can use the same media files.
The Xbox test used cached Redux poster and fan-art files in the NXDK profile
to display artwork offline.

For MPEG-4 Part 2 (Xvid) AVI with stereo MP3, build the optional FFmpeg prefix
with the [AVI recipe patch](../tools/nxdk/patches/ffmpeg-avi-xvid.patch) applied
to XbFoundry/xbdk's FFmpeg 9.1-3 PKGBUILD. This adds the AVI demuxer, MPEG-4
parser and decoder, and floating-point MP3 decoder. Supply that prefix through
`KODI_XBOX_FFMPEG_PREFIX`. When building the recipe against this fork's pinned
NXDK headers, declare `void *_aligned_realloc(void *, size_t, size_t);` in the
FFmpeg Xbox compatibility header. Kodi supplies the implementation at link time.

## MPEG-2 playback on original Xbox

NXDKPlayer uses the XODK v0.1.7 MPEG video decoder for local MPEG-2 program
streams with MPEG-1 Layer II audio. The demultiplexer reads through Kodi's file
interface. Kodi queues stereo PCM through SDL and draws a YUY2 texture through
NV2A. The build uses NXDK throughout. Open a local .mpg from Videos → Files.

For a reproducible hardware benchmark, configure with
`-DKODI_XBOX_TEST_MOVIE=Q:/clips/benchmark.mpg -DKODI_XBOX_TEST_720P=ON`.
Place the test stream under `clips` beside the XBE. The test requests 720p
when the console lists that mode. Interactive builds use the normal display
selection. The [capture comparison](../tests/xbdk-video/README.md) uses the
encoded stream as the reference.

On a 128 MiB Xbox, the initial Kodi integration reached frame 107 of the
1,800-frame 720p30 MPEG-2/MP2 clip. The 720p60 HDMI recording contained six
beeps and 101 distinct pictures before motion stopped. The standalone player
showed all 1,800 pictures on the same console. Sustained 720p30 with sound
in Kodi remains unverified.

## How to Debug
- First we need to build NXDK libs as Debug. To do that build hello++ example with `DEBUG = y` added to `samples/hello++/Makefile`
- Debug executable will be quite big because of symbols. Before building apply [this](https://github.com/xbmc4xbox/kodi4xbox/blob/master/docs/resources/debug_kodi.patch) patch:
  ```bash
  curl -L https://raw.githubusercontent.com/xbmc4xbox/kodi4xbox/master/docs/resources/debug_kodi.patch | git apply
  ```
- Build Kodi in same way as described above, but make sure to build Debug version. You do that by setting `-DCMAKE_BUILD_TYPE` to `Debug`
- After succesfull build, open Xemu, load ISO from build folder and then close Xemu. After that, start debugging from within Visual Studio Code by pressing `CTRL+SHIFT+D` and then `F5`

## CI artifacts

Pull requests and pushes to `master` build Kodi, the pinned SDK and the separate
exception/RTTI probe. The workflow uploads the ISO, packaged application, runtime
probe and toolchain identity as a GitHub Actions artifact. It uses the repository's
existing token permissions. Automatic nightly release publication is replaced by
these artifacts; releases can be published separately after validation.
