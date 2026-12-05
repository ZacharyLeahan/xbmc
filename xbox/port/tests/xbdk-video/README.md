# Xbox FFmpeg decode probe

This standalone XBE reads a fast-start MP4 named `D:\clip.mp4` and times video packet reads and decoding through the final delayed frame. It displays the frame count, elapsed milliseconds and FFmpeg status. A status of zero and the expected frame count indicate completion. Audio, presentation, Kodi and opening the file are outside the timing interval.

The Windows build used a built NXDK, Clang and LLD on PATH, plus two [XBDK release packages](https://github.com/XbFoundry/xbdk/releases/tag/xbox-packages) unpacked into the same temporary directory: `ffmpeg-9.1-3-xbox.pkg.tar.zst` and `xbdk-0.r864.0185ae2b7dc5-1-xbox.pkg.tar.zst`. The probe uses XBDK's aligned reallocator, the decimal parser from Kodi's existing PDCLib patch, and local x87 rounding functions. Attempts with the stock math and decimal conversion stubs asserted in xemu.

```sh
python tests/xbdk-video/build.py --nxdk /path/to/built/nxdk --xbdk-prefix /path/to/unpacked/opt/xbfoundry/xbox --out build/video-objects
mkdir -p build/video-disc
cp build/video-objects/default.xbe build/video-disc/
ffmpeg -f lavfi -i testsrc2=size=1280x720:rate=30 -t 10 -c:v libx264 -profile:v baseline -pix_fmt yuv420p -b:v 4M -movflags +faststart build/video-disc/clip.mp4
extract-xiso -c "$PWD/build/video-disc" "$PWD/build/video.iso"
```

The December 4, 2026 xemu 0.8.139 run on a 64 MiB emulated Xbox decoded all 300 frames in 5,928 guest milliseconds with status zero. The clip was progressive Constrained Baseline H.264 at approximately 4.01 Mbit/s. The guest's `KODI_VIDEO_PROBE` record holds the frame count, elapsed milliseconds and signed result in three little-endian 32-bit fields. The physical Xbox decoded that clip in 13,038 ms (23.01 fps). The one-minute 720p24 version took 64,892 ms for 1,440 frames (22.19 fps). Both returned status zero. The probe ignores audio and omits conversion and presentation.

## Physical A/V comparison

Use a one-minute `testsrc2` sequence at 1280x720, with a white 160x120 box in
the top left and a stereo 1 kHz beep during the first 80 ms of each second.
Use the same sequence for both encoders. The Kodi tests use progressive
Constrained Baseline H.264 at 4 Mbit/s with 48 kHz stereo AAC. The standalone
XODK 0.1.7 sample uses MPEG-2 video at 8 Mbit/s, 4:2:0, two B-frames and
a 15-frame GOP, with stereo 224 kbit/s MP2 in a program stream.

For a continuous Cam Link recording of the 30 fps MPEG-2 clip, FFmpeg and
NumPy can compare the decoded source with the captured pictures and measure
flash-to-beep offsets using the audio and video packet timestamps. Include a
few seconds of menu before and after playback. For the stock sample's 480p60
capture, the active picture is 720x360 at (0,60).

```sh
python tests/xbdk-video/compare-capture.py benchmark.mpg capture.mkv --crop 720:360:0:60
```

Omit `--crop` for a full-frame native 720p60 capture. Positive offsets mean
the captured beep follows the flash. These offsets include the HDMI capture
chain. The player's drift counters compare its internal clocks.

### December 4, 2026 hardware results

Kodi on the 128 MiB Xbox used NXDK, FFmpeg H.264, stereo AAC, the NV2A YUY2
texture path and a 480p60 HDMI signal. The source sequence lasted 60 seconds.
Here, submitted pictures count Kodi uploads. Only the standalone MPEG-2
comparison below matched every HDMI picture against its source.

| Kodi source | Elapsed | Frames decoded | New pictures submitted | Audio queue underruns |
| --- | ---: | ---: | ---: | ---: |
| 1280x720 at 24 fps | 99.858 s | 1,440 | 1,435 | 1,429 |
| 1280x720 at 30 fps | 120.676 s | 1,800 | 1,780 | 1,791 |
| 854x480 at 24 fps | 64.929 s | 1,440 | 1,373 | 672 |
| 854x480 at 24 fps, fast-decode encode | 60.005 s | 1,440 | 1,351 | 3 |
| 640x360 at 30 fps | 59.991 s | 1,800 | 1,787 | 0 |

Koos's XODK 0.1.7 standalone player decoded the MPEG-2 clip in 60.0 s with
zero skips and zero sound gaps. The stock sample requested a 640x480 draw
surface. A second sample changed only the mode request to 1280x720. The Cam
Link recorded both HDMI audio and video, with 44.1 kHz stereo capture audio.
All 60 source flash/beep pairs matched to within 0.1 ms before playback.

| HDMI signal | Source frames seen | Capture frames | Beep after flash, first / last | Offset change | Player drift, first / last |
| --- | ---: | ---: | ---: | ---: | ---: |
| 720x480p60 | 1,800 / 1,800 | 3,600 | 81.8 / 80.2 ms | -1.6 ms | +1.3 / +1.2 ms |
| 1280x720p60 | 1,800 / 1,800 | 3,600 | 81.7 / 80.6 ms | -1.1 ms | +1.3 / +1.2 ms |

At 480p60, each source frame appeared twice. At 720p60, 1,796 appeared twice,
two appeared once and two appeared three times. In both runs the capture
timestamps advanced in 16 or 17 ms steps throughout playback. Native-HD
decode time averaged 15.6 ms, with a longest frame of 38.4 ms. The player's
internal drift and the offset measured at the capture input use different clocks.

### High-motion movie test on NXDK Kodi

A 90-second excerpt starting at 01:29:10 in a 1280×536, 24000/1001 fps
source ran on the physical 128 MiB Xbox with 720p60 HDMI output. Each MP4
used stereo AAC at 48 kHz and 128 kb/s. The three completed trials decoded
all 2,158 pictures. Kodi counted new pictures submitted for display.

| Video encode | Wall time | New pictures submitted | Audio queue underruns |
| --- | ---: | ---: | ---: |
| H.264 Constrained Baseline, CRF 20, fastdecode, 854×358 | 92.384 s | 2,091 | 353 |
| MPEG-4 Part 2, q=4, 854×358 | 90.003 s | 2,148 | 0 |
| MPEG-4 Part 2, q=4, 1024×428 | 89.997 s | 2,131 | 0 |

The 1152×482 MPEG-4 trial froze on a picture matching source time 0.83 s.
The 1024×428 HDMI capture put audio about 42 ms behind video near both ends
of the scene. The measurement compares the captured soundtrack and picture
against the encoded clip and includes capture-chain timing.

To reproduce the 1024-wide encode from this limited-range BT.709 source,
preserve the source frame rate and convert the matrix for the NV2A YUY2 path.

```sh
ffmpeg -i input.mp4 -map 0:v:0 -map 0:a:0 \
  -vf 'scale=1024:-2:flags=lanczos:in_color_matrix=bt709:out_color_matrix=bt601,setsar=1' \
  -c:v mpeg4 -q:v 4 -bf 0 -pix_fmt yuv420p \
  -colorspace smpte170m -color_primaries bt709 -color_trc bt709 \
  -c:a aac -ac 2 -ar 48000 -b:a 128k -movflags +faststart output.mp4
```

The same scene was retested with less compression (`-q:v 2`) and a longer
maximum keyframe interval (`-g 120`). Both completed runs decoded 2,158
pictures and recorded zero audio queue underruns.

| Encode | Elapsed | Pictures submitted | Source SSIM¹ |
| --- | ---: | ---: | ---: |
| 1024×428, q=4 (previous run) | 89.997 s | 2,131 | 0.98352 |
| 854×358, q=2, g=120 | 89.997 s | 2,143 | 0.98655 |
| 960×402, q=2, g=120 | 90.000 s | 2,131 | 0.98752 |
| 1024×428, q=2, g=120 | Froze at source time 1.63 s | — | 0.98790 |

¹ SSIM compares the encoded file, scaled back to 1280×536, with the
color-matrix-converted source on the host. At 960×402 the captured sound
followed the picture by approximately 50 ms near the start, 50 ms near the
middle and 42 ms near the end. These are single-scene results.

### Xodi nightly comparison on the same Xbox

The boot dashboard reported an August 19 build, `80c44fdf-py2`. A separate
install used the December 4, 2026 [Python 3 nightly](https://github.com/antonic901/xbmc4xbox-redux/releases/tag/nightly-py3).
System Information reported Xodi 5.0, Git `49ca06e9a6`. The release asset and
active executable were verified by SHA-256. The same 128 MiB Xbox supplied
1280×720 progressive 60 Hz HDMI video and stereo sound for both players.

In the film excerpt, 406 source pictures were sufficiently distinct from
their neighbors for individual matching between seconds 3 and 82. The
identical 960×402 MPEG-4 Part 2 file yielded 406 matches on the nightly and
394 on NXDK Kodi. Both ran in real time. The nightly also showed 406 of 406
on the 1280×536 q=2 encode and kept pace through the end of the scene.
The December 4 [Python 2 nightly](https://github.com/antonic901/xbmc4xbox-redux/releases/tag/nightly-py2),
`52351a790f`, independently matched all 406 at both resolutions.
The 1280-wide movie encode used `-c:v mpeg4 -q:v 2 -bf 0` with the default
GOP, stereo AAC at 128 kb/s and the source rate of 24000/1001 fps. A
stream-copy excerpt from the High-profile H.264 original opened its decoder
on the Python 3 build. Both the remote launch and a controller launch from
Videos left the interface on screen without displaying the movie.

| One-minute 1280×720 sequence in Xodi | Unique source pictures matched at HDMI | Audio beeps detected |
| --- | ---: | ---: |
| MPEG-2 at 30 fps, stereo MP2 | 1,797 / 1,800 | 60 / 60 |
| MPEG-4 Part 2 at 30 fps, stereo AAC | 1,788 / 1,800 | 60 / 60 |
| MPEG-4 Part 2 at 60 fps, stereo AAC | 3,592 / 3,600 | 60 / 60 |

For MPEG-4 at 30 fps, all 12 missing pictures preceded the first visible
source picture. The 60 fps MPEG-4 encode used q=4, no B-frames and a maximum
GOP of 120 at roughly 13.7 Mbit/s. The matched pictures appeared in order.
Capture timestamp steps stayed at or below 17 ms while the pattern was visible.

### NXDK frame handoff retest on the 128 MiB Xbox

With the NV2A YUY2 path, the player used to replace a picture whenever a
newer one became due, including pictures the GUI had yet to upload. The
paced handoff keeps an unconsumed picture until it is late by 125 ms at
23.976 fps and lets the GUI consume pictures in order when the audio clock
advances by several pictures at once.

| 90-second MPEG-4 Part 2 scene with stereo AAC | Wall time | Kodi uploads / decoded | Audio queue underruns |
| --- | ---: | ---: | ---: |
| 960×402, q=2, GOP 120 | 89.985 s | 2,154 / 2,158 | 0 |
| 1280×536, q=2, default GOP | 110.820 s | 2,137 / 2,158 | 1,593 |
| 1280×536, same file, experimental two-vblank swap interval | 97.589 s | 2,065 / 2,158 | 646 |

At 960 wide, HDMI matching found 406/406 identifiable pictures, up from
394/406. The captured audio lagged video by about 42 ms at both the 2 s
and 87 s checkpoints. The 1280-wide capture reached source time 89.965 s.
Reducing the display update rate improved elapsed time but increased missed
uploads, so the interactive build retains the original swap interval.

Launch reliability remains a separate failure. A repeat of the 1152×482
q=4 test froze during the first second, and a repeat of the successful 960
file froze around 2.8 s. Both required a console restart. In xemu the
1152-wide file hit the audio-clock watchdog at 0 ms with 12,288 samples
still queued. A stream-copy of the same video without audio advanced beyond
45 seconds in xemu. Increasing the SDL DMA buffer count from two to four
still hit the same watchdog with sound. The physical Xbox log ends before
its first progress report, so the emulator result does not establish what
locked the console.

On the physical Xbox, an audio isolation test used the same XBE and the
same 1152×482 compressed video packets (SHA-256
`a62fac4a3fe52932792e266c686f78c51c8862d612ac2fe0b4eed215cbd8f82f`).
The Cam Link froze on source frame 14 (0.584 s) with the audio track removed
and frame 13 (0.542 s) with the original stereo AAC. Kodi logged 0 Hz and
48,000 Hz respectively. The start of the captured soundtrack matched the
source in the AAC run. Both runs required a reboot before the first 5 s
player report. Removing the movie's audio is insufficient to prevent the
physical freeze.

In a separate silent run, startup tracing recorded three completed video
decodes. On the GUI thread the first YUY2 pack returned, then the log
ended at the entry marker for the upload counter. There was no recorded
texture bind or draw for that picture. The trace cannot distinguish a
stalled call from records lost when the console locked.

A diagnostic build decoded the original 1152×482 video and stereo AAC,
converted the pictures to 576×241 RGB and used the regular Kodi texture
upload. The first 10 seconds completed in 12.945 s with 240 decoded
pictures, 161 uploads and 104 audio queue underruns.
With the full original file, the last changing HDMI picture matched source
time 89.923 s and the soundtrack ended about 128.2 s after its first
matched sample. The Xbox held the picture and did not return to Redux
within the 190 s observation window. This bypass advanced well beyond
the native upload path's startup failure, but changed the texture size,
pixel conversion and timing together.

The recovered Xbox log reached media time 90.000 s in 128.150 s of wall
time. Kodi decoded 2,158 pictures, counted 1,806 renderer uploads and
recorded 1,227 audio queue underruns. The persisted log ends before the
`OnPlayBackEnded` callback and player-thread exit seen in the 10 s run.
The last saved lines do not identify the blocking call.
