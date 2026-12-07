# Kodi playback core on XODK

This Xbox title runs the same CXboxMP4 playback loop as the NXDK port with an SDL3 host for NV2A presentation, audio and controller input. The full XODK application in xbox/xodk/application includes the Movies library and its resume dialog.

Use XODK 0.1.11, LLVM 21 and a clean FFmpeg n9.1 source tree. Put the LLVM tools on PATH, set XODK_SDK to the extracted SDK, and run from the repository root in Bash.

```sh
chmod +x xbox/xodk/player/ffmpeg-cc
bash xbox/xodk/player/build-ffmpeg.sh /path/to/FFmpeg-n9.1
make -f xbox/xodk/player/Makefile
```

Deploy the player to its own writable Xbox HDD directory. Beside default.xbe, put the absolute Xbox AVI path on line one of movie.txt and the initial position in seconds on line two. The tested configuration decodes MPEG-4 Part 2 and stereo MP3. A toggles pause, left and right seek ten seconds, and B saves the path and position to bookmark.txt and returns to the dashboard. Copy bookmark.txt to movie.txt to replay from that position. playback.log records counters and the first displayed stream timestamp.

The full Kodi application enables a compact MP3 index on 64 MiB consoles.
For a two-stream interleaved OpenDML AVI it keeps audio packet positions across
the entire file. A seek starts at a known audio packet before the video
keyframe, then decodes forward to the requested time. Audio-directed seeks
and non-interleaved playback use the complete index.

### Checking AVI seek accuracy

Build the host FFmpeg libraries with `avi-compact-index.patch` applied and
point `PKG_CONFIG_PATH` at that build. From the repository root, run these
commands in a temporary output directory by setting `out` to its path.

```sh
mkdir -p "$out"
tests=xbox/xodk/player/tests
ffmpeg -v error -y -f lavfi -i testsrc2=size=160x96:rate=24 \
  -f lavfi -i sine=frequency=937:sample_rate=48000 -t 12 -c:v mpeg4 -bf 0 \
  -g 12 -q:v 4 -ac 2 -c:a libmp3lame -b:a 128k "$out/short.avi"
python3 "$tests/opendml-fixture.py" "$out/short.avi" "$out/indexed.avi"
cc -std=c17 "$tests/avi-seek.c" -o "$out/avi-seek" \
  $(pkg-config --static --cflags --libs libavformat libavcodec libavutil)
"$out/avi-seek" "$out/indexed.avi"
```

The test compares the positions, timestamps and sizes of audio and video packets
after seven forward and backward seeks, then checks that an audio-directed seek
restores the dense index. It also accepts a full-length two-stream OpenDML AVI.
