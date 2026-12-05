#!/usr/bin/env python3
"""Materialize the original Xbox build from shared Omega files and Xbox overrides."""
import filecmp
import hashlib
import shutil
import tempfile
from pathlib import Path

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
    if target.is_file() and filecmp.cmp(source, target, shallow=False):
        continue
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as temp:
        pending = Path(temp.name)
    try:
        shutil.copy2(source, pending)
        pending.replace(target)
    finally:
        pending.unlink(missing_ok=True)
print(stage.as_posix())
