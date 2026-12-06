#!/usr/bin/env python3
"""Gather the screens the walkthroughs laid out (FOLDER/NAME.layout, from
run_walkthroughs.sh with WALK_LAYOUTLOG=FOLDER) into one file for
layoutcheck, in walkthrough name order.

Most of them are a game's rooms in the same layout with other words, so a
screen is kept only if its rows, as LAYOUTCHECK gives their kinds, are a
sequence of kinds the game (its walkthroughs' name, without a part number)
has not shown before. The walkthroughs are the whole net; this is the fast
one.

    layoutcollect.py FOLDER LAYOUTCHECK > layout/screens.txt
"""
import os
import re
import subprocess
import sys


def records(path):
    with open(path, encoding="ascii") as f:
        lines = f.read().splitlines()
    for i in range(0, len(lines) - 2, 3):
        yield "\n".join(lines[i:i + 3])


def main():
    folder, checker = sys.argv[1], sys.argv[2]
    seen = set()
    screens = []  # (walkthrough, record), each record once
    for file in sorted(os.listdir(folder)):
        if file.endswith(".layout"):
            name = file[:-len(".layout")]
            for rec in records(os.path.join(folder, file)):
                if rec not in seen:
                    seen.add(rec)
                    screens.append((name, rec))

    # The kinds of each screen's rows, one block per screen, in order.
    text = "".join("# s\n%s\n" % rec for _, rec in screens)
    out = subprocess.run([checker], input=text, capture_output=True,
                         text=True, check=True).stdout
    blocks = out.split("\n== ")
    assert len(blocks) == len(screens)

    kept = set()
    last = None
    for (name, rec), block in zip(screens, blocks):
        lines = block.split("\n")
        flags = lines[0].split(":", 1)[1]
        kinds = tuple(l.split("|")[0].strip() for l in lines[1:] if l)
        key = (re.sub(r"_\d+$", "", name), flags, kinds)
        if key in kept:
            continue
        kept.add(key)
        if name != last:
            print("# " + name)
            last = name
        print(rec)


main()
