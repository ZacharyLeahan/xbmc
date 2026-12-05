# Kodi playback core on XODK

This Xbox title runs the same CXboxMP4 playback loop as the NXDK port with an SDL3 host for NV2A presentation, audio and controller input. The full XODK application in xbox/xodk/application includes the Movies library and its resume dialog.

Use XODK 0.1.8, LLVM 21 and a clean FFmpeg n9.1 source tree. Put the LLVM tools on PATH, set XODK_SDK to the extracted SDK, and run from the repository root in Bash.

```sh
chmod +x xbox/xodk/player/ffmpeg-cc
bash xbox/xodk/player/build-ffmpeg.sh /path/to/FFmpeg-n9.1
make -f xbox/xodk/player/Makefile
```

Deploy the player to its own writable Xbox HDD directory. Beside default.xbe, put the absolute Xbox AVI path on line one of movie.txt and the initial position in seconds on line two. The tested configuration decodes MPEG-4 Part 2 and stereo MP3. A toggles pause, left and right seek ten seconds, and B saves the path and position to bookmark.txt and returns to the dashboard. Copy bookmark.txt to movie.txt to replay from that position. playback.log records counters and the first displayed stream timestamp.
