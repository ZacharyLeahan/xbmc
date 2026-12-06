"""Add two OpenDML index sections per stream to a short FFmpeg AVI test clip."""
from pathlib import Path
import struct
import sys


def chunks(data, start, end):
    while start + 8 <= end:
        name, size = struct.unpack_from("<4sI", data, start)
        finish = start + 8 + size
        if finish > end:
            raise ValueError("Invalid chunk length")
        yield name, start, finish
        start = finish + size % 2


def make_fixture(source, destination):
    data = bytearray(source.read_bytes())
    if data[:4] != b"RIFF" or data[8:12] != b"AVI ":
        raise ValueError("Expected a short RIFF AVI")
    top = list(chunks(data, 12, len(data)))
    header = next((p, end) for tag, p, end in top if tag == b"LIST" and data[p+8:p+12] == b"hdrl")
    lists = [(p, end) for tag, p, end in chunks(data, header[0]+12, header[1])
             if tag == b"LIST" and data[p+8:p+12] == b"strl"]
    movi = next(p for tag, p, _ in top if tag == b"LIST" and data[p+8:p+12] == b"movi")
    _, idx, end = next(c for c in top if c[0] == b"idx1")
    entries = list(struct.iter_unpack("<4sIII", bytes(data[idx+8:end])))
    if len(lists) != 2:
        raise ValueError("Expected one video and one MP3 stream")
    for stream, (start, end) in enumerate(lists):
        stream_id = f"{stream:02}".encode()
        reserved = next(p for tag, p, last in chunks(data, start+12, end)
                        if tag == b"JUNK" and last-p >= 64)
        packets = [(tag, flags, movi+8+off, size) for tag, flags, off, size in entries
                   if tag[:2] == stream_id]
        if len(packets) < 100 or any(data[p:p+4] != tag for tag, _, p, _ in packets):
            raise ValueError("Expected FFmpeg's relative idx1 packet offsets")
        tag = packets[0][0]
        directory = bytearray(struct.pack("<HBBI4sIII", 4, 0, 0, 2, tag, 0, 0, 0))
        split = len(packets)//2
        for part in (packets[:split], packets[split:]):
            index = bytearray(struct.pack("<HBBI4sQI", 2, 0, 1, len(part), tag, 0, 0))
            for _, flags, p, size in part:
                index.extend(struct.pack("<II", p+8, size | (0 if flags & 16 else 0x80000000)))
            directory.extend(struct.pack("<QII", len(data), len(index)+8, len(part)))
            data.extend(b"ix" + stream_id + struct.pack("<I", len(index)) + index)
        data[reserved:reserved+4] = b"indx"
        data[reserved+8:reserved+8+len(directory)] = directory
    struct.pack_into("<I", data, 4, len(data)-8)
    destination.write_bytes(data)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("Usage: opendml-fixture.py input.avi output.avi")
    make_fixture(Path(sys.argv[1]), Path(sys.argv[2]))
