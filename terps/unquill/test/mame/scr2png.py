#!/usr/bin/env python3
"""scr2png.py FILE.scr... - write each Spectrum screen as FILE.png, at double
size. Flashing cells are drawn unflashed.
"""
import struct
import sys
import zlib


def rows(scr):
    for y in range(192):
        line = (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2
        out = bytearray()
        for column in range(32):
            bits = scr[line + column]
            attr = scr[6144 + (y >> 3) * 32 + column]
            level = 0xFF if attr & 0x40 else 0xD7
            for k in range(8):
                c = attr & 7 if bits & 0x80 >> k else attr >> 3 & 7
                out += bytes(level * (c >> b & 1) for b in (1, 2, 0)) * 2
        yield bytes(out)
        yield bytes(out)


def chunk(kind, data):
    return (struct.pack(">I", len(data)) + kind + data
            + struct.pack(">I", zlib.crc32(kind + data)))


for name in sys.argv[1:]:
    with open(name, "rb") as f:
        scr = f.read()
    image = b"".join(b"\0" + r for r in rows(scr))
    with open(name.rsplit(".", 1)[0] + ".png", "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n"
                + chunk(b"IHDR", struct.pack(">IIBBBBB", 512, 384, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(image))
                + chunk(b"IEND", b""))
