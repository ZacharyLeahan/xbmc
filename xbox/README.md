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


### FTP and Games

The XODK build provides an FTP server on TCP port 21. Under **Settings → Services → FTP server**,
set the username and password, then enable the service. Fresh profiles start with FTP disabled.
Find the Xbox's LAN address under **System information → Network**, then enter it and those credentials in an FTP client. The root lists accessible partitions by letter, the running application under `/Q`, and a readable optical disc under `/D`. Both active and passive clients can transfer and resume files. Plain FTP
sends credentials and file contents in clear text, so use it on a trusted LAN.

Games uses the local folders in the Programs source named **Games**, or the Games folders
on E, F and G when that source is absent. A game folder must contain a `default.xbe`.
For Redux titles, publisher, release year and existing play history, copy the Redux profile's
`Database/MyPrograms1.db` into the Omega profile's `userdata/Database` directory while
the dashboards are idle. Omega reads this catalog and records new launches in its own
`XboxGameHistory.db`. Covers are loaded from installed game folders. Select a game and
open Information to read its overview. The home panel orders recently played titles first.

From the Games wall, open the left menu to browse by genre, publisher, or year.
**Update library** scans each installed game's `default.nfo`, `program.nfo`, or
`_resources/default.xml` and saves local metadata in `XboxGameMetadata.db`.
After scanning, these filters also work on a fresh Omega profile with local game metadata.
For installations without a title in their metadata, the scan reads the embedded XBE title.
Information shows the cover, year, publisher, genres and overview when those are available.
Omega can use JPEG or PNG `poster_small`, `poster`, and `fanart` files in
`_resources/artwork`. A small poster takes priority on the cover wall.
Choose **Media info** under Viewtype to read the selected game's overview as you browse.
Choose the play-count sort to order titles by their imported and subsequent Omega launches.
**Last played** in the left menu opens the same 25-title selection shown on Home.
When a title supplies features, **Game features** groups games by their metadata labels,
such as Local multiplayer or System Link. Omega reads both Redux feature columns and
repeated `generalfeature` and `onlinefeature` elements in local game metadata.

Use the context menu on an installed game to add it to **Favourites**. Omega can launch
these shortcuts, Redux `RunXBE` shortcuts and `PlayDisc()` entries for a mounted game disc.
Choose **Saved games** in the same menu to browse the selected game's hard-disk save
slots. Select a slot to see its timestamp and folder under `E:\UDATA`.
An existing Omega profile keeps its chosen debug-overlay setting. A fresh profile
starts with the overlay hidden.

For a custom dashboard, pass `'-DKODI_XBOX_DASHBOARD_PATH=E:\Dashboard\default.xbe'`
to the XODK build script, substituting the installed dashboard path. Exit uses
the system dashboard on builds that leave this option empty.

File Manager shows the mounted hard disk drives on a profile with no file sources.
Configured file sources keep their names and locks. A readable Xbox data disc appears as
**DVD drive**. The application files remain accessible under **Home folder**.
Select `default.xbe` in the root of a game disc to boot it. File Manager can
also launch executables on a hard disk or copy files from a readable disc.
The Emulators shortcut honors a configured Programs source named **Emulators**.
Without that source it looks for Emulators folders on E, F and G.
