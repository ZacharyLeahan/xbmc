# Kodi 21.3 Omega on the original Xbox

This branch builds on Team Kodi's 21.3-Omega tag (a3a448d26b). Use the normal
[Windows build instructions](../docs/README.Windows.md) from the repository root.
Original Xbox builds start in this directory.

## Build the Xbox application

From the repository root on an NXDK build host:

    bash xbox/build.sh

To enable the FFmpeg movie formats, supply the Xbox FFmpeg installation:

    bash xbox/build.sh -DKODI_XBOX_FFMPEG_PREFIX=/path/to/xbox-ffmpeg

The script stages sources under xbox/build, uses the NXDK selected by NXDK_DIR,
and generates default.xbe, its companion xiso directory and Kodi.iso in the
corresponding *-nxdk build directory. The [port notes](port/docs/README.NXDK.md)
give the compiler requirements, patched SDK revision and FFmpeg recipe.

## Source layout

Files listed in shared-files.txt come from this checkout of upstream Kodi.
port/ contains the Xbox-only sources, vendored dependencies and Xbox versions
of shared files. Edit the tracked source. prepare.py assembles the source and
asset tree consumed by the Xbox CMake project. This keeps console home-screen
preferences, game launching and playback changes scoped to the Xbox build.

The Xbox port derives from [Nikola Antonić's Kodi port](https://github.com/xbmc4xbox/kodi4xbox)
and [the playback fork](https://github.com/ZacharyLeahan/kodi4xbox).
The import includes the local playback and library changes developed on top of
a899de6518a051a09942229c6cd22e1aaca42195. Ported files retain their license
notices. The MPEG-2 path uses [Koos's XODK decoder](https://github.com/kooscode/xodk)
with the input adapter in port/lib/xodk-video.

## XODK compatibility target

With Koos's XODK v0.1.8 and LLVM 21.1.8 installed, run from the repository root:

    make -f xbox/xodk/Makefile XODK_SDK=/path/to/xodk

This builds a separate Xbox executable using upstream Omega's CEvent and XODK's
thread and C++ exception runtime. It checks timeout, cross-thread signal and
auto-reset behavior when run. The full application currently uses NXDK, SDL2,
pbGL and its Xbox-target FFmpeg libraries. Moving the application to XODK also
requires adapting its startup, platform I/O, controller and renderer interfaces
and rebuilding C++ dependencies for XODK's ABI.
