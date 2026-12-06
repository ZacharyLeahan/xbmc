#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out="$root/build/playback-tests"
mkdir -p "$out"
ffmpeg -hide_banner -loglevel error -y \
  -f lavfi -i testsrc2=size=352x240:rate=25 \
  -f lavfi -i sine=frequency=440:sample_rate=48000 \
  -t 6 -c:v mpeg1video -b:v 900k -c:a mp2 -ac 2 -f mpeg "$out/fixture.mpg"
"${CC:-clang}" -O1 -g -fsanitize=address,undefined \
  "$root/tests/playback/decoder.c" -lm -o "$out/decoder-test"
"$out/decoder-test" "$out/fixture.mpg"
"$out/decoder-test" "$out/fixture.mpg" callbacks

# B pictures reorder presentation timestamps, and not every PES packet has one.
ffmpeg -hide_banner -loglevel error -y \
  -f lavfi -i sine=frequency=937:sample_rate=48000:duration=8 \
  -itsoffset 0.25 -f lavfi -i testsrc2=size=320x180:rate=24:duration=7 \
  -map 1:v -map 0:a -fps_mode passthrough -threads 1 -c:v mpeg2video -g 12 -bf 2 \
  -q:v 4 -ac 2 -c:a mp2 -b:a 192k -f vob "$out/timestamps.mpg"
python3 "$root/tests/playback/sparse-pts.py" "$out/timestamps.mpg" "$out/sparse.mpg"
"${CXX:-c++}" -std=c++17 -O1 -I"$root/tests/playback/host" -I"$root/lib/xodk-video" \
  "$root/tests/playback/program_stream.cpp" "$root/lib/xodk-video/media/video/program_stream.cpp" \
  -o "$out/timestamp-test"
"$out/timestamp-test" "$out/timestamps.mpg" "$out/sparse.mpg"
