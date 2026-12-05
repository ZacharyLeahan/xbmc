"""Compare a Cam Link recording of the testsrc2 flash/beep fixture with the encoded source."""
import argparse
import json
import re
import subprocess

import numpy as np


def decode(ffmpeg, path, options):
    proc = subprocess.run(
        [ffmpeg, "-hide_banner", "-nostats", "-copyts", "-i", path, *options, "-"],
        capture_output=True, check=True,
    )
    return proc.stdout, proc.stderr.decode(errors="replace")


def video(ffmpeg, path, crop=None):
    filters = ([f"crop={crop}"] if crop else []) + ["scale=80:48:flags=area", "format=gray", "showinfo"]
    raw, log = decode(ffmpeg, path, [
        "-an", "-vf", ",".join(filters), "-fps_mode", "passthrough", "-f", "rawvideo",
    ])
    frames = np.frombuffer(raw, np.uint8).reshape(-1, 48, 80)
    pts = [float(m) for m in re.findall(r" n:\s*\d+\s+pts:\s*-?\d+\s+pts_time:([\d.e+-]+)", log)]
    if len(pts) != len(frames):
        raise ValueError("Missing video timestamps")
    return frames, np.array(pts)


def beeps(ffmpeg, path):
    raw, log = decode(ffmpeg, path, [
        "-vn", "-af", "aformat=sample_fmts=s16:channel_layouts=mono,ashowinfo", "-f", "s16le",
    ])
    blocks = re.findall(r"n:\d+ pts:-?\d+ pts_time:([^ ]+).*?rate:(\d+) nb_samples:(\d+)", log)
    pts, rates, lengths = map(np.array, zip(*[(float(t), int(r), int(n)) for t, r, n in blocks]))
    samples = np.frombuffer(raw, "<i2")
    boundaries = np.r_[0, np.cumsum(lengths)]
    if len(samples) != boundaries[-1] or len(np.unique(rates)) != 1:
        raise ValueError("Incomplete or variable-rate audio")
    step = round(rates[0] * 0.0005)
    windows = samples[:len(samples) // step * step].reshape(-1, step).astype(np.float32)
    active = np.sqrt(np.mean(windows**2, axis=1)) > 350
    starts = np.flatnonzero(active & ~np.r_[False, active[:-1]])
    if not len(starts):
        raise ValueError("No beeps detected")
    starts = starts[np.r_[True, np.diff(starts) * step > rates[0] / 10]] * step
    # Host audio can have timestamp gaps. Anchor each onset to its own decoded block.
    blocks = np.searchsorted(boundaries[1:], starts, side="right")
    return pts[blocks] + (starts - boundaries[blocks]) / rates[blocks]


def offsets(frames, pts, sound, expected):
    white = frames[:, 2:6, 2:8].mean(axis=(1, 2)) > 210
    flashes = pts[np.flatnonzero(white & ~np.r_[False, white[:-1]])]
    sound = sound[(sound >= pts[0] - 0.4) & (sound <= pts[-1] + 0.4)]
    if len(flashes) != expected or len(sound) != expected:
        raise ValueError(f"Expected {expected} markers, found {len(flashes)} flashes and {len(sound)} beeps")
    return (sound - flashes) * 1000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source")
    parser.add_argument("capture")
    parser.add_argument("--crop", help="active capture rectangle in FFmpeg width:height:x:y form")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args()
    ref, ref_pts = video(args.ffmpeg, args.source)
    cap, cap_pts = video(args.ffmpeg, args.capture, args.crop)
    fps = 1 / np.median(np.diff(ref_pts))
    # The colour bars along the lower edge identify playback amid menu frames.
    bars = np.median(ref[::7, 46], axis=0)
    visible = np.flatnonzero(np.abs(cap[:, 46].astype(float) - bars).mean(axis=1) < 32)
    if not len(visible):
        raise ValueError("No test pattern found. Check the capture crop.")
    cap, cap_pts = cap[visible], cap_pts[visible]
    # Remove static image differences caused by matrix conversion and downscaling.
    src_motion = ref.astype(np.float32) - np.median(ref[::7], axis=0).astype(np.float32)
    cap_motion = cap.astype(np.float32) - np.median(cap[::13], axis=0).astype(np.float32)
    src_motion[:, :6, :9] = 0
    cap_motion[:, :6, :9] = 0
    ids = []
    for picture, t in zip(cap_motion, cap_pts):
        center = round((t - cap_pts[0]) * fps)
        lo, hi = max(0, center - 12), min(len(ref), center + 13)
        if hi <= lo:
            raise ValueError("Capture outside search window for sustained playback")
        error = np.abs(src_motion[lo:hi] - picture).mean(axis=(1, 2))
        ids.append(lo + int(np.argmin(error)))
    ids = np.array(ids)
    counts = np.bincount(ids, minlength=len(ref))
    expected = round(len(ref) / fps)
    source_offset = offsets(ref, ref_pts, beeps(args.ffmpeg, args.source), expected)
    captured_offset = offsets(cap, cap_pts, beeps(args.ffmpeg, args.capture), expected)
    result = {
        "source_frames": len(ref), "matched_source_frames": int(np.count_nonzero(counts)),
        "capture_frames_during_picture": len(cap), "missing_source_frames": int(sum(counts == 0)),
        "copies_per_source_frame_histogram": {int(n): int(sum(counts == n)) for n in np.unique(counts)},
        "out_of_order_matches": int(sum(np.diff(ids) < 0)),
        "capture_interval_ms_min_max": [float(x) for x in (np.min(np.diff(cap_pts))*1000, np.max(np.diff(cap_pts))*1000)],
        "source_beep_minus_flash_ms_first_last": source_offset[[0, -1]].tolist(),
        "capture_beep_minus_flash_ms_first_last": captured_offset[[0, -1]].tolist(),
        "offset_change_ms": float(captured_offset[-1] - captured_offset[0]),
    }
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
