#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Prepare a Neverball catalog update from a tagged GitHub release and its full Xbox ZIP."""

import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path
from zipfile import ZipFile

from verify_release import CATALOG, verify


def notes_for_tv(body):
    """Keep release text and lists readable in Kodi's plain text viewer."""
    text = re.sub(r"^#{1,6} +", "", body, flags=re.MULTILINE)
    text = re.sub(r"\[([^\]]+)\]\(https?://[^)]+\)", r"\1", text)
    return text.replace("**", "").replace("`", "").replace("\r\n", "\n").strip()


def release_entry(tag, archive):
    repo = "ZacharyLeahan/neverball-nxdk"
    response = subprocess.check_output(
        ["gh", "release", "view", tag, "--repo", repo, "--json", "tagName,isDraft,assets,body"]
    )
    release = json.loads(response)
    if release["isDraft"] or release["tagName"] != tag:
        raise ValueError("Choose a published release tag")
    asset = next(asset for asset in release["assets"] if asset["name"] == archive.name)
    with archive.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    if asset["size"] != archive.stat().st_size or asset["digest"] != "sha256:" + digest:
        raise ValueError("Local ZIP does not match the GitHub asset")
    with ZipFile(archive) as package:
        executable, = (name for name in package.namelist() if name.endswith("/default.xbe"))
        root, _ = executable.split("/")
        with package.open(executable) as stream:
            xbe = hashlib.file_digest(stream, "sha256").hexdigest()
    return dict(tag=tag, asset=archive.name, bytes=asset["size"], sha256=digest,
                xbe_sha256=xbe, archive_root=root, notes=notes_for_tv(release["body"]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag")
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    catalog = json.loads(CATALOG.read_text(encoding="utf-8"))
    entry = release_entry(args.tag, args.archive)
    verify("neverball", args.archive, entry)
    if entry != catalog["releases"]["neverball"]:
        catalog["releases"]["neverball"] = entry
        catalog["revision"] += 1
        data = json.dumps(catalog, ensure_ascii=False, indent=2) + "\n"
        if len(data.encode()) > 32768:
            raise ValueError("Catalog exceeds the dashboard's 32 KiB limit")
        staged = CATALOG.with_suffix(".tmp")
        staged.write_text(data, encoding="utf-8", newline="\n")
        staged.replace(CATALOG)
