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

The Xbox port derives from [Nikola AntoniÃ„â€¡'s Kodi port](https://github.com/xbmc4xbox/kodi4xbox)
and [the playback fork](https://github.com/ZacharyLeahan/kodi4xbox).
The import includes the local playback and library changes developed on top of
a899de6518a051a09942229c6cd22e1aaca42195. Ported files retain their license
notices. The MPEG-2 path uses [Koos's XODK decoder](https://github.com/kooscode/xodk)
with the input adapter in port/lib/xodk-video.

## XODK application

The Xbox fork also builds the full Kodi Omega application with XODK 0.1.8,
SDL3 and its OpenGL implementation. Use LLVM 21.1.8, NASM, GNU patch, the matching SDK source
checkout with its lwIP submodule initialized, and a clean FFmpeg n9.1 source tree.

    export XODK_SDK=/absolute/path/to/installed/xodk
    export XODK_SOURCE=/absolute/path/to/xodk-sources
    bash xbox/xodk/player/build-ffmpeg.sh /absolute/path/to/FFmpeg
    bash xbox/xodk/application/build.sh

Copy the contents of xbox/build/omega-xodk/xiso to a separate application
directory on the console. The NXDK package has its own build directory.
This FFmpeg configuration targets the MPEG-4 Part 2 and MP3 AVI movie library.
On XODK the player uploads the decoder's Y, U and V planes directly. The NV2A samples
the three textures and converts the picture to RGB during rendering. The XODK
FFmpeg recipe restores the 32-bit MMX inverse transform from FFmpeg n4.4 for
8-bit MPEG-4 Part 2 playback on the console's Pentium III processor.

The independent event-runtime smoke test can still be built with:

    make -f xbox/xodk/Makefile XODK_SDK=/path/to/xodk
