# Games wall preview memory test

This diagnostic runs the Estuary Games wall on a 64 MiB xemu guest. It opens All Games, focuses two different tiles in wall view, and returns to Home 30 times. The Xbox build handles focus, the preview delay, FFmpeg decode, rendering and window teardown.

[Measured results and screen samples](RESULTS.md)

## Build and run

1. Create a **private copy** of the XODK source tree produced by `xbox/prepare.py`. Run `python instrument.py STAGE XODK_SOURCE` from this folder. Compile the staged application using the normal XODK Release recipe with `KODI_XBOX_HD_MENUS=OFF`. Package the diagnostic as an XBE. The hook runs automatically when Kodi reaches Home.
2. Use two disk copies from the same dashboard snapshot. Use the same 64 MiB settings, SD Estuary skin, game index, artwork, profile and diagnostic XBE on both. Install the app at `E:\Kodi-Omega-Parity\` so it can write the scanouts beside the executable. Use a disposable profile. The route changes the Games view.
3. Use a five-column wall with the top row visible. The route selects zero-based items 2 and 4. Identify the installation associated with each selected item in **wall sort order**. In the preview disk, install a blue clip for item 2 and a red clip for item 4, as `_resources\media\preview.avi` under each native game's folder. The control disk should have neither clip nor an alternate match for either game. Keep both posters identical across the two guests.
4. Create the calibration clips with FFmpeg. Substitute blue and red for COLOR in `ffmpeg -f lavfi -i "color=COLOR:s=256x192:r=16,drawgrid=width=35:height=32:thickness=4:color=white,scroll=horizontal=0.008:vertical=0.007" -t 15 -c:v mpeg4 -q:v 2 preview.avi`. Contrasting moving grids let the audit distinguish correct playback, a stale clip and a frozen decoded frame.
5. Launch the app from a fresh dashboard boot in each guest. After `PreviewQA cycle=30 stage=Home`, retrieve `portable_data/kodi.log` and the 150 `snap*.rgb` files from each disk into separate folders. Run `python audit.py COVER_FOLDER PREVIEW_FOLDER results.csv`. Open representative images to confirm framing and a redrawn Estuary Home. Each RGB24 scanout is 180 × 120.

## Reading the measurements

Each cycle samples the selected tile twice, around 700 guest milliseconds apart, and samples Home after the Programs window closes. The hook reads the displayed SD framebuffer at one pixel in four on both axes. The first five cycles are warm-up. The audit compares the first and last five-cycle medians within cycles 6–30. Available physical RAM includes the whole guest. Texture bytes sum allocated OpenGL texture storage and exclude other GPU allocations. These are checkpoint measurements, so brief peaks between samples can be higher.

For each tile the audit checks two crops inside the preview, away from selection borders and the clock. At least eight of 195 pixels must change by more than 40 in one channel and both frames must have the expected color. A cover-only pass requires a static crop in both frames. For different wall geometry or fixture colors, recalibrate the audit against a full scanout first.
