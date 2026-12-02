#!/usr/bin/env python3
"""z80fix.py IN OUT - copy a .z80 snapshot so that MAME can load it.

A version 2 or 3 .z80 may store a 16K page uncompressed, with a length of
0xFFFF. MAME 0.288's loader does not take those: it leaves the machine in
its ROM's start-up. This writes each such page compressed instead, and
copies everything else as it is. Exit status 0 if OUT was written, 1 if IN
needs no change (OUT is not written), 2 on error.
"""
import sys


def compress(page):
    out = bytearray()
    i, n = 0, len(page)
    while i < n:
        b = page[i]
        run = 1
        while i + run < n and page[i + run] == b and run < 255:
            run += 1
        if run >= 5 or (b == 0xED and run >= 2):
            out += bytes((0xED, 0xED, run, b))
            i += run
        elif b == 0xED:
            # A single ED: the byte after it may not start a block.
            out.append(0xED)
            i += 1
            if i < n:
                out.append(page[i])
                i += 1
        else:
            out.append(b)
            i += 1
    return bytes(out)


def main():
    if len(sys.argv) != 3:
        print(__doc__, file=sys.stderr)
        return 2
    d = open(sys.argv[1], 'rb').read()
    if len(d) < 32 or d[6] | d[7] << 8:
        return 1		# version 1: one block, always fine
    i = 32 + (d[30] | d[31] << 8)
    out = bytearray(d[:i])
    changed = False
    while i + 3 <= len(d):
        length, page = d[i] | d[i + 1] << 8, d[i + 2]
        if length == 0xFFFF:
            data = compress(d[i + 3:i + 3 + 16384])
            out += bytes((len(data) & 0xFF, len(data) >> 8, page)) + data
            i += 3 + 16384
            changed = True
        else:
            out += d[i:i + 3 + length]
            i += 3 + length
    if not changed:
        return 1
    open(sys.argv[2], 'wb').write(out)
    return 0


sys.exit(main())
