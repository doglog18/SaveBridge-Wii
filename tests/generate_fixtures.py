#!/usr/bin/env python3
"""Generate artificial test data for mocked NAND only. Never restore these to a Wii."""
import binascii
import pathlib
import struct
import sys

out = pathlib.Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
b = bytearray(0xbe6c0)
b[:4] = b"RNOD"
b[7424:7428] = b"RNHD"
for i in range(40):
    start = 4 + 74 * i
    name = f"Fixture{i:02}".encode("utf-16be")
    b[start+2:start+2+len(name)] = name
    struct.pack_into(">II", b, start+24, 0x80000001+i, 0x12345678)
crc_at = 0x1f1de
struct.pack_into(">H", b, crc_at, binascii.crc_hqx(b[:crc_at], 0))
(out / "fixture.dat").write_bytes(b)
# Real title ID formats exercise the parser; the contents are invented.
# First title is the ID expected by the existing empty-signature mock test.
for n, title in enumerate(("0001000052535045", "00010000525a5045",
                           "00010000525a5445", "00010000534a4f45")):
    body = bytearray(b"SBW1" + title.encode("ascii"))
    def entry(kind, path, data=b""):
        raw = path.encode("ascii")
        body.extend(bytes((kind, len(raw))) + raw + bytes((0, 3, 1, 0)))
        if kind == 2:
            body.extend(struct.pack(">I", len(data)) + data)
    entry(1, "folder")
    entry(2, "folder/save.bin", f"Synthetic mock fixture {n}".encode())
    entry(2, "save.bin", bytes(range(256)) * (n+1))
    body.append(0)
    body.extend(struct.pack(">I", binascii.crc32(body)))
    (out / f"{title}.sbw").write_bytes(body)
