# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Zach Leahan
# License text: ../../LICENSES/MIT
"""Read and decode every referenced cover in the active Xbox emulator catalog."""
import argparse
import csv
import getpass
import io
import os
from collections import Counter
from ftplib import FTP, error_perm
from pathlib import Path
from PIL import Image


def inspect(ftp, art, profile):
    if not art:
        return "unmapped", "", "", ""
    if art.startswith("special://profile/"):
        path = profile + "/" + art[len("special://profile/"):]
    elif len(art) > 2 and art[1:3] == ":\\":
        path = "/" + art[0] + art[2:].replace("\\", "/")
    else:
        return "unsupported path", "", "", ""
    try:
        data = io.BytesIO()
        ftp.retrbinary("RETR " + path, data.write)
        data.seek(0)
        with Image.open(data) as image:
            image.load()
            return "decoded", image.format, image.width, image.height
    except (error_perm, OSError, ValueError) as exc:
        return str(exc), "", "", ""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host")
    parser.add_argument("profile", help="Absolute FTP path to the active userdata directory")
    parser.add_argument("report", type=Path)
    parser.add_argument("--user", default="xbox")
    args = parser.parse_args()
    cache = {}
    counts = Counter()
    profile = args.profile.rstrip("/")
    with FTP(args.host, timeout=30) as ftp:
        ftp.login(args.user, os.getenv("XBOX_FTP_PASSWORD") or getpass.getpass())
        catalog = io.BytesIO()
        ftp.retrbinary("RETR " + profile + "/emulators.tsv", catalog.write)
        with args.report.open("w", newline="", encoding="utf-8-sig") as output:
            writer = csv.writer(output)
            writer.writerow(["platform", "title", "rom", "artwork", "status", "format", "width", "height"])
            for row in catalog.getvalue().decode("utf-8-sig").splitlines():
                platform, title, rom, _, _, art, _ = row.split("\t")
                if art not in cache:
                    cache[art] = inspect(ftp, art, profile)
                writer.writerow([platform, title, rom, art, *cache[art]])
                counts[cache[art][0]] += 1
    print(dict(counts))
    return int(any(status != "decoded" for status in counts))


if __name__ == "__main__":
    raise SystemExit(main())
