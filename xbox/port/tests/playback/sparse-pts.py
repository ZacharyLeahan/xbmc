#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Remove PTS/DTS from the ends of an FFmpeg-generated MPEG-2 program stream."""

from pathlib import Path
import sys

source, destination = map(Path, sys.argv[1:])
data = bytearray(source.read_bytes())
offset = 0
stamps = []
while offset + 14 <= len(data):
    offset = data.find(b'\x00\x00\x01', offset)
    if offset < 0:
        break
    code = data[offset + 3]
    if code == 0xBA:  # MPEG-2 pack header, plus its stuffing bytes.
        offset += 14 + (data[offset + 13] & 7)
    elif code >= 0xBB:
        start = offset + 6
        offset = start + int.from_bytes(data[start - 2:start], 'big')
        if code == 0xE0 and data[start] & 0xC0 == 0x80 and data[start + 1] & 0x80:
            stamps.append(start)
    else:
        offset += 4

assert len(stamps) > 30, "Fixture has too few timestamped video packets"
for start in stamps[:7] + stamps[-8:]:
    size = 10 if data[start + 1] & 0x40 else 5
    data[start + 1] &= 0x3F
    data[start + 3:start + 3 + size] = b'\xff' * size
destination.write_bytes(data)
