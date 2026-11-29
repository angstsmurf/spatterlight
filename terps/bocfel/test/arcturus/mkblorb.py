#!/usr/bin/env python3
"""mkblorb.py STORY.z5 OUT.zblorb: the Arcturus test Blorb.

The story, three checkerboard PNGs (Pict 1-3) of 320 pixels wide and 96,
72 and 56 high, each in its own colours, and the ARCI chunk that turns on
@arc_image: two 16-bit words, the extension version (1) and the band
width (0)."""
import struct
import sys
import zlib


def png(width, height, colour1, colour2):
    rows = b"".join(
        b"\0" + b"".join(bytes(colour1 if (x // 20 + y // 20) % 2
                               else colour2) for x in range(width))
        for y in range(height))

    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff))
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height,
                                         8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def iff(kind, data):
    return (kind + struct.pack(">I", len(data)) + data
            + (b"\0" if len(data) % 2 else b""))


def main():
    with open(sys.argv[1], "rb") as f:
        story = f.read()
    resources = [
        (b"Exec", 0, b"ZCOD", story),
        (b"Pict", 1, b"PNG ", png(320, 96, (200, 40, 40), (240, 200, 60))),
        (b"Pict", 2, b"PNG ", png(320, 72, (40, 80, 200), (120, 220, 240))),
        (b"Pict", 3, b"PNG ", png(320, 56, (40, 160, 40), (200, 240, 200))),
    ]
    # The resource index comes first, then the resources it points at.
    position = 12 + 8 + 4 + 12 * len(resources)
    index, body = b"", b""
    for usage, number, kind, data in resources:
        index += usage + struct.pack(">II", number, position)
        chunk = iff(kind, data)
        body += chunk
        position += len(chunk)
    body += iff(b"ARCI", struct.pack(">HH", 1, 0))
    form = (b"IFRS" + iff(b"RIdx", struct.pack(">I", len(resources)) + index)
            + body)
    with open(sys.argv[2], "wb") as f:
        f.write(b"FORM" + struct.pack(">I", len(form)) + form)


if __name__ == "__main__":
    main()
