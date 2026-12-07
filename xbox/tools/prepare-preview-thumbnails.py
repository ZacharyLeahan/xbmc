"""Prepare thumbnails from each game's local preview when its indexed cover is missing."""
import argparse
import getpass
import hashlib
import os
from ftplib import FTP, error_perm
from pathlib import Path
import subprocess
import tempfile
from PIL import Image, ImageStat


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host")
    parser.add_argument("catalog", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--user", default="xbox")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    rows = [line.split("\t") for line in args.catalog.read_text(encoding="utf-8").splitlines()]
    with FTP(args.host, timeout=30) as ftp, tempfile.TemporaryDirectory() as temp:
        ftp.login(args.user, os.environ.get("XBOX_FTP_PASSWORD") or getpass.getpass())
        for row in rows:
            art, video = row[5:7]
            if art or len(video)<3 or video[1:3] != ":\\": continue
            key = hashlib.sha256(video.lower().encode()).hexdigest()[:20]
            relative = Path("preview-thumbs") / (key+".jpg")
            target = args.output / relative
            target.parent.mkdir(exist_ok=True)
            if not target.exists():
                local = Path(temp) / ("preview"+Path(video).suffix)
                remote = "/"+video[0]+video[2:].replace("\\","/")
                try:
                    with local.open("wb") as f: ftp.retrbinary("RETR "+remote, f.write, 131072)
                except (OSError, error_perm) as exc:
                    print(video, exc, flush=True)
                    continue
                # Select among several frames to avoid black fades and flat title cards.
                pattern = str(Path(temp)/"frame-%02d.jpg")
                frames = list(Path(temp).glob("frame-*.jpg"))
                for frame in frames: frame.unlink()
                subprocess.run([args.ffmpeg,"-v","error","-i",str(local),"-an","-vf",
                                "fps=1/2,scale=256:192:force_original_aspect_ratio=decrease",
                                "-frames:v","8","-q:v","3",pattern],capture_output=True)
                choices = []
                for frame in Path(temp).glob("frame-*.jpg"):
                    with Image.open(frame) as im:
                        contrast = ImageStat.Stat(im.convert("L")).stddev[0]
                    if contrast >= 12: choices.append((contrast,frame))
                if not choices: continue
                target.write_bytes(max(choices)[1].read_bytes())
            row[5] = "special://profile/"+relative.as_posix()
    with (args.output/"emulators.tsv").open("w",encoding="utf-8",newline="") as f:
        for row in rows: f.write("\t".join(row)+"\n")


if __name__ == "__main__":
    main()
