"""Check 30 SD Estuary browsing cycles using guest logs and RGB scanouts."""
import argparse
import csv
import re
from pathlib import Path
from statistics import median

STAGES = {"A1": (10001, 2), "A2": (10001, 2), "B1": (10001, 4),
          "B2": (10001, 4), "Home": (10000, 0)}
ROW = re.compile(r"PreviewQA cycle=(\d+) stage=(\w+) window=(\d+) item=(\d+) "
                 r"freeKiB=(\d+) texBytes=(\d+)")

def scanout(folder, cycle, phase):
    raw = (folder / f"snap{cycle:02}-{phase}.rgb").read_bytes()
    if len(raw) != 180 * 120 * 3:
        raise ValueError(f"Short scanout at cycle {cycle}, phase {phase}")
    return raw

def region(frame, center):
    return [frame[(180*y+x)*3:(180*y+x)*3+3]
            for y in range(12, 25) for x in range(center-7, center+8)]

def color(pixels):
    for index, name in ((0, "red"), (2, "blue")):
        other = 2 - index
        if sum(p[index] > 135 and p[index] > 2*p[1] and p[index] > 2*p[other]
               for p in pixels) > 45:
            return name
    return "cover"

def home_menu(raw):
    # Fixed left navigation, below the clock and outside the changing recent artwork.
    return b"".join(raw[(180*y+2)*3:(180*y+49)*3] for y in range(12,113))

def audit(folder, clips, writer, reference_home):
    samples = {}
    for match in ROW.finditer((folder/"kodi.log").read_text(errors="replace")):
        n, stage, window, item, free, texture = match.groups()
        key = (int(n), stage)
        if key in samples or (int(window), int(item)) != STAGES[stage]:
            raise ValueError(f"Unexpected navigation at {key}")
        samples[key] = (int(free), int(texture))
    expected = {(n, stage) for n in range(1, 31) for stage in STAGES}
    if samples.keys() != expected:
        raise ValueError(f"Missing or unexpected checkpoints: {samples.keys() ^ expected}")
    mismatches = 0
    for n in range(1, 31):
        if home_menu(scanout(folder, n, 9)) != reference_home:
            raise ValueError(f"Estuary Home menu differs in {folder.name}, cycle {n}")
        for title, phase, center, hue in (("A", 3, 88, "blue"), ("B", 6, 155, "red")):
            a = region(scanout(folder, n, phase), center)
            b = region(scanout(folder, n, phase + 1), center)
            changed = sum(max(abs(x-y) for x,y in zip(u,v)) > 40 for u,v in zip(a,b))
            want = hue if clips else "cover"
            good = color(a) == color(b) == want and (changed >= 8 if clips else changed == 0)
            mismatches += not good
            free, texture = samples[n, title+"2"]
            writer.writerow((folder.name,n,title,free,texture,color(a),color(b),changed,good))
        writer.writerow((folder.name,n,"Home",*samples[n,"Home"],"","","",""))
    for stage in ("A2","B2","Home"):
        warm = [samples[n,stage] for n in range(6,31)]
        free, texture = zip(*warm)
        print(f"{folder.name} {stage}: median free {median(free):g} KiB, "
              f"early/late five-cycle medians {median(free[:5]):g}/{median(free[-5:]):g} KiB, "
              f"resident textures {min(texture)}..{max(texture)} bytes")
    return mismatches

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cover_only", type=Path)
    parser.add_argument("with_previews", type=Path)
    parser.add_argument("output_csv", type=Path)
    args = parser.parse_args()
    with args.output_csv.open("w", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(("run","cycle","stage","free_KiB","texture_bytes","frame_1",
                         "frame_2","changed_pixels_of_195","visually_passed"))
        reference_home = home_menu(scanout(args.cover_only, 1, 9))
        failures = audit(args.cover_only, False, writer, reference_home)
        failures += audit(args.with_previews, True, writer, reference_home)
    print(f"{120-failures}/120 tile checks passed")
    raise SystemExit(1 if failures else 0)
