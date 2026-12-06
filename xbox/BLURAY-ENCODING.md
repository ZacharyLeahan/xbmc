# Encoding a Blu-ray movie for original Xbox Omega

For a progressive 23.976 fps film on a standard 1080p SDR Blu-ray, start at **720 pixels wide**, keep the source frame rate and use MPEG-4 Part 2 video with stereo MP3 in an AVI. Crop the black bars first. A scope film can then use 720×302, while a 2:1 film uses 720×360. **720p** means 720 lines high and is a different workload. A 60 Hz TV normally displays each film frame across several refreshes.

## Encode a difficult scene first

Use a feature remux that preserves the disc's original compressed picture and audio. Keep that file as the master. Inspect streams with `ffprobe -hide_banner "feature.mkv"`. Choose the intended language and check whether subtitles are necessary. The example assumes a square-pixel BT.709 SDR source with the main audio first. If there are several tracks, change `0:a:0` to the correct audio stream. HDR and interlaced material need their own conversion decisions.

Check several bright scenes for constant black bars. For example, `ffmpeg -ss 00:20:00 -i "feature.mkv" -t 20 -vf cropdetect -an -f null -` prints candidate crop rectangles. Preview the result, including credits and captions. The crop below belongs specifically to *Parasite*. Replace it for your film or remove the crop filter for a full-frame picture.

Run this as a single command with an FFmpeg build that includes the native MPEG-4 encoder and libmp3lame. Pick a demanding 90 seconds with motion, grain or rapid cuts.

```sh
ffmpeg -ss 01:46:10 -i "feature.mkv" -t 90 -map 0:v:0 -map 0:a:0 -vf "crop=1920:804:0:138,scale=720:-2:flags=lanczos:in_color_matrix=bt709:out_color_matrix=bt601,setsar=1" -c:v mpeg4 -vtag XVID -pix_fmt yuv420p -bf 0 -mbd rd -trellis 2 -cmp satd -subcmp satd -qmin 1 -q:v 2 -c:a libmp3lame -ac 2 -ar 48000 -b:a 192k "movie-test.avi"
```

The command keeps the source cadence, rounds the scaled height to an even number, and selects one video and one audio stream. Use an adjacent `movie-test.en.srt` for English text subtitles, or render required Blu-ray bitmap subtitles into the picture during conversion. Check their placement after cropping. The tested *Parasite* encode included English subtitles over Korean audio.

## Choose the full-film settings

| Physical Xbox test | What to take from it |
| --- | --- |
| *Babygirl*, 720×360, quality 2 | A demanding 90-second segment delivered all 2,158 marked source frames with zero audio underruns. Quality 2 is a practical first encode. |
| *Parasite*, 720×302, quality 1 | Two 90-second scenes each delivered all 2,158 marked frames with zero underruns. The installed full encode was 3,703,212,188 bytes. Try `-q:v 1` for more detail if the film fits and the console passes both scenes. |
| *Parasite*, 1280×536 | Some constant-quality trials missed frames. A bitrate-limited variant passed both short scenes and an eight-minute test with all 11,509 marked frames and zero underruns. This is a scene-tested alternative, with full-feature retail verification still open. |

To try the wider variant, use `scale=1280:-2`, replace `-qmin 1 -q:v 2` with `-b:v 3900k -maxrate 7200k -bufsize 1800k -g 48 -qmin 2`, and keep the rest of the example. Compare motion and fine dark detail against the 720-wide version on your TV. A larger picture can lose texture under a bitrate cap.

Play each sample from the Xbox hard drive with sound. Check a second difficult scene, seek forward and back, stop, and resume. For instrumented tests, compare presented frames and audio underruns with the source and capture cadence. The physical encode trials above used 720×480 HDMI at 60 Hz. Once satisfied, remove `-ss` and `-t`, choose a new output filename and encode the feature. Check that the file is **under 4 GiB** for FATX. Quality-based size varies with grain, duration and scene complexity. Validate the completed file with `ffmpeg -v error -xerror -i "movie.avi" -map 0:v:0 -map 0:a:0 -f null -` and test late-film playback on the console.

## What the Xbox player does to sustain playback

* The XODK build uses a Pentium III MMX inverse transform and optimized half-pixel motion compensation for MPEG-4 Part 2. The NV2A GPU samples the decoded Y, U and V planes and converts them to RGB, saving CPU work on each picture. [FFmpeg build and patches](xodk/player/build-ffmpeg.sh)
* The player releases library artwork before decoder startup. For large interleaved OpenDML AVI files on a 64 MiB console, a compact MP3 index preserves enough memory for late seeks while retaining video keyframe positions. The player also uses the precise resume bookmark and continues showing video if audio ends first. [AVI index patch](xodk/player/avi-compact-index.patch) · [Xbox player](port/xbmc/cores/NXDKPlayer.cpp)
* Koos’s separate MPEG-2 path accepts progressive 4:2:0 video and stereo MP2 in a program stream. The fork handles sparse picture timestamps, sizes the queue to available memory and respects the signaled color matrix. A 720p30 test showed all 1,800 pictures on a 64 MiB xemu guest. This result applies to that decoder and clip. [MPEG-2 player](port/xbmc/cores/XboxMpeg2.cpp)

See the [Xbox build guide](README.md) to enable FFmpeg and the [Omega comparison](OMEGA-PARITY.md) for the current playback and resume results.
