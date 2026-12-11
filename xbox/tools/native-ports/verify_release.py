#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check a local release ZIP before updating the Play release catalog."""

import argparse
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile


CATALOG = Path(__file__).resolve().parents[2] / "xodk/application/nativeports/releases.json"


def verify(game, archive):
    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    release = catalog["releases"][game]
    with archive.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    if archive.stat().st_size != release["bytes"] or digest != release["sha256"]:
        raise ValueError("ZIP size or SHA-256 differs from the catalog")

    with ZipFile(archive) as package:
        entries = package.namelist()
        executable = "default.xbe" if game == "sk2" else "SuperMarioWar/default.xbe"
        if game == "sk2" and entries != [executable]:
            raise ValueError("The launcher release must contain only default.xbe")
        if game == "smw":
            data = "SuperMarioWar/data/"
            if not any(name.startswith(data) and not name.endswith("/") for name in entries):
                raise ValueError("The game package is missing its data")
            if any(name not in (executable, "SuperMarioWar/") and not name.startswith(data)
                   for name in entries):
                raise ValueError("Unexpected file in the game package")
        names = set()
        for name in entries:
            parts = name.rstrip("/").split("/")
            if any(part in ("", ".", "..") or len(part.encode()) > 42 or
                   any(ord(c) < 32 or c in '\\<>:"|?*' for c in part) for part in parts):
                raise ValueError(f"Unsupported FATX path: {name}")
            key = "/".join(parts).casefold()
            if key in names:
                raise ValueError(f"Duplicate FATX path: {name}")
            names.add(key)
        if package.testzip() is not None:
            raise ValueError("ZIP CRC verification failed")
        with package.open(executable) as stream:
            if hashlib.file_digest(stream, "sha256").hexdigest() != release["xbe_sha256"]:
                raise ValueError("Executable SHA-256 differs from the catalog")
    print(f"{game} {release['tag']}: verified {len(entries)} entries")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", choices=("sk2", "smw"))
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    verify(args.game, args.archive)
