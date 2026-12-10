#!/usr/bin/env python3
"""Materialize the original Xbox build from shared Omega files and Xbox overrides."""
import filecmp
import gzip
import hashlib
import shutil
import tempfile
from pathlib import Path

from tools.build_splash import render

xbox = Path(__file__).resolve().parent
root = xbox.parent
port = xbox / "port"
inputs = {name: root / name for name in
          (xbox / "shared-files.txt").read_text(encoding="utf-8").splitlines()}
for source in port.rglob("*"):
    if source.is_file():
        name = source.relative_to(port).as_posix()
        if name in inputs:
            raise ValueError(f"{name} is both shared and overridden")
        inputs[name] = source

# Use a fresh source directory when the inventory changes so removed assets
# cannot slip into a later XISO. Preserve timestamps on unchanged inputs.
inventory = hashlib.sha256("\n".join(sorted(inputs)).encode()).hexdigest()[:16]
stage = xbox / "build" / f"src-{inventory}"
for name, source in inputs.items():
    target = stage / name
    generated = None
    if name == "addons/webinterface.default/js/kodi-webinterface.js":
        # Share the HTTP listener and its authenticated origin with notifications.
        original = source.read_bytes()
        if original.count(b"socketsPort: 9090,") != 1:
            raise ValueError("Review the upstream Chorus2 WebSocket port default")
        generated = original.replace(b"socketsPort: 9090,", b"socketsPort: location.port || 80,")
    elif name == "media/splash.jpg":
        generated = render(root)
    elif name.startswith("addons/resource.language.") and name.endswith("/resources/strings.po"):
        extra = xbox / "language" / (name.split("/")[1] + ".po")
        if extra.is_file():
            generated = source.read_bytes().rstrip() + b"\n\n" + extra.read_bytes()
    if target.is_file() and (target.read_bytes() == generated if generated is not None else
                             filecmp.cmp(source, target, shallow=False)):
        continue
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as temp:
        pending = Path(temp.name)
    try:
        if generated is None:
            # A changed input can come from a checkout with older timestamps.
            # Mark the staged replacement as new so incremental builds see it.
            shutil.copy(source, pending)
        else:
            pending.write_bytes(generated)
        pending.replace(target)
    finally:
        pending.unlink(missing_ok=True)
# Safari and other browsers can fetch these precompressed startup assets.
# Compress the staged copy, which includes the Xbox WebSocket-port change.
for asset in ("js/kodi-webinterface.js", "themes/base/css/base.css"):
    source = stage / "addons/webinterface.default" / asset
    compressed = gzip.compress(source.read_bytes(), compresslevel=9, mtime=0)
    target = source.with_suffix(source.suffix + ".gz")
    if not target.is_file() or target.read_bytes() != compressed:
        with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as temp:
            temp.write(compressed)
            pending = Path(temp.name)
        try:
            pending.replace(target)
        finally:
            pending.unlink(missing_ok=True)
print(stage.as_posix())
