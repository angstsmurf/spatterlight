#!/usr/bin/env python3
"""Converts the SingleStepTests 68000 vectors to the flat binary form that
m68ktest reads.

    m68ktest_convert.py <folder of *.json.gz> <output folder>

The vectors are at github.com/SingleStepTests/680x0, folder 68000/v1. Run
this with python3 -I: the vectors are downloaded data.
"""
import gzip
import json
import os
import struct
import sys

REGS = ["d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7",
        "a0", "a1", "a2", "a3", "a4", "a5", "a6", "usp", "ssp", "sr", "pc"]


def state(s):
    out = struct.pack(">19I", *[s[r] & 0xffffffff for r in REGS])
    out += struct.pack(">I", len(s["ram"]))
    for address, value in s["ram"]:
        out += struct.pack(">IB", address & 0xffffffff, value & 0xff)
    return out


def main():
    src, dst = sys.argv[1], sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    for name in sorted(os.listdir(src)):
        if not name.endswith(".json.gz"):
            continue
        with gzip.open(os.path.join(src, name), "rt") as f:
            tests = json.load(f)
        with open(os.path.join(dst, name[:-8] + ".bin"), "wb") as out:
            for t in tests:
                label = t["name"].encode("ascii", "replace")[:200]
                out.write(struct.pack(">H", len(label)) + label)
                out.write(struct.pack(">2H", *t["initial"]["prefetch"]))
                out.write(state(t["initial"]))
                out.write(state(t["final"]))


main()
