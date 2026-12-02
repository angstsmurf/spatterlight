#!/usr/bin/env python3
"""scrdiff.py GOT.scr WANT.scr OUT.png - show two Spectrum screens and where
they differ, for a failed picture test.

The PNG has three panels, each 256x192 at double size: GOT (what UnQuill
drew), WANT (what the game drew on MAME), and the differences, where a pixel
that is on in GOT only is red, on in WANT only is green, and a cell whose
attribute alone differs is grey. Flashing cells are drawn unflashed. Prints
how many pixels and attribute cells differ.
"""
import struct
import sys
import zlib

PALETTE = [(0, 0, 0), (0, 0, 0xD7), (0xD7, 0, 0), (0xD7, 0, 0xD7),
           (0, 0xD7, 0), (0, 0xD7, 0xD7), (0xD7, 0xD7, 0), (0xD7, 0xD7, 0xD7),
           (0, 0, 0), (0, 0, 0xFF), (0xFF, 0, 0), (0xFF, 0, 0xFF),
           (0, 0xFF, 0), (0, 0xFF, 0xFF), (0xFF, 0xFF, 0), (0xFF, 0xFF, 0xFF)]


def pixel(scr, x, y):
    a = (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3
    return scr[a] >> (7 - (x & 7)) & 1


def attr(scr, x, y):
    return scr[6144 + (y >> 3) * 32 + (x >> 3)]


def colour(scr, x, y):
    a = attr(scr, x, y)
    bright = 8 if a & 0x40 else 0
    return PALETTE[(a & 7 if pixel(scr, x, y) else a >> 3 & 7) + bright]


def png(path, w, h, rows):
    raw = b''.join(b'\0' + bytes(r) for r in rows)

    def chunk(kind, data):
        c = kind + data
        return struct.pack('>I', len(data)) + c + \
            struct.pack('>I', zlib.crc32(c) & 0xFFFFFFFF)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b'IDAT', zlib.compress(raw, 9)))
        f.write(chunk(b'IEND', b''))


def main():
    if len(sys.argv) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    got = open(sys.argv[1], 'rb').read()
    want = open(sys.argv[2], 'rb').read()
    gap, scale = 8, 2
    w = (3 * 256 + 2 * gap) * scale
    rows, pixels, cells = [], 0, set()
    for y in range(192):
        row = []
        for panel in range(3):
            for x in range(256):
                if panel == 0:
                    c = colour(got, x, y)
                elif panel == 1:
                    c = colour(want, x, y)
                else:
                    g, v = pixel(got, x, y), pixel(want, x, y)
                    if g != v:
                        pixels += 1
                        c = (0xFF, 0x40, 0x40) if g else (0x40, 0xFF, 0x40)
                    elif attr(got, x, y) != attr(want, x, y):
                        cells.add((x >> 3, y >> 3))
                        c = (0x80, 0x80, 0x80)
                    else:
                        c = (0xFF, 0xFF, 0xFF) if g else (0x20, 0x20, 0x20)
                row += c * scale
            if panel < 2:
                row += (0x60, 0x60, 0x60) * (gap * scale)
        rows += [row] * scale
    png(sys.argv[3], w, 192 * scale, rows)
    print(f"{pixels} pixels, {len(cells)} attribute cells differ")
    return 0


sys.exit(main())
