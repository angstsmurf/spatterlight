#!/usr/bin/env python3
"""Checks of the @arc_image opcode of the Arcturus graphics extension.

The story of arcturus/ (arctest.inf) draws pictures into the band above the
main window, one step to a key press.  Each case runs it under v6trace.py
and checks the band at every event of the script (a key, a new window size,
the quit at the end of a session): how high the band is when the event is
sent, and which pictures were drawn into it since the event before, as
(x, width, height).  The band is
8 x mode pixels at a scale of window width / 320, at most graphics_max_scale
(4), so in an 800 pixel wide window mode 12 is 240 pixels high and mode 9
180; a picture is stretched to the band whatever its own height.

    check_arcturus.py [--build DIR]     (default build/Debug)

run_v6_traces.py runs the same cases among its own, as traces to compare
from one build to the next.
"""

import os
import re
import sys
import tempfile
import shutil

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
BLORB = os.path.join(HERE, "arcturus", "arctest.zblorb")
BARE = os.path.join(HERE, "arcturus", "arctest.z5")

KEY = "key:a"
# The trace doesn't see the sizes of the windows an autorestore brings back,
# so the height of the band is unknown until something changes it.
UNSEEN = None


def at(width, height, ratio=None):
    """The band of HEIGHT drawn across a window WIDTH pixels wide."""
    ratio = min(width / 320.0, 4.0) if ratio is None else ratio
    return [(round((width - 320 * ratio) / 2), round(320 * ratio), height)]


# (case, story, [(script, Tracer options)], [(step, band height, draws)]):
# the last step the story printed, and the band at the next event.
CASES = [
    ("arcturus-steps", BLORB, [([KEY] * 8, {})], [
        (1, 240, at(800, 240)),
        (2, 180, at(800, 180)),
        (3, 0, []),             # mode 7 isn't supported
        (4, 0, []),             # no picture 99
        (5, 240, at(800, 240)),
        (6, 0, []),             # the undo took the picture away
        (7, 180, at(800, 180)),  # picture 3 is stretched to the band
        (8, 0, []),             # picture 0
    ]),
    ("arcturus-resize", BLORB,
     [([KEY, "arrange:1000x700", "arrange:1000x150", "arrange:1600x900",
        "arrange:800x600", KEY, KEY, KEY, KEY, "arrange:1000x700", KEY,
        KEY, KEY], {})], [
        (1, 240, at(800, 240)),
        (2, 180, at(800, 180)),
        (2, 225, at(1000, 225)),
        (2, 0, []),             # taller than the window: not shown
        (2, 288, at(1600, 288)),  # scaled by 4, not 5, and centred
        (2, 180, at(800, 180)),
        (3, 0, []),
        (4, 0, []),
        (5, 240, at(800, 240)),
        (6, 0, []),
        (6, 0, []),             # nothing to redraw
        (7, 225, at(1000, 225)),
        (8, 0, []),
    ]),
    ("arcturus-wide", BLORB, [([KEY] * 8, dict(width=1600, height=900))], [
        (1, 384, at(1600, 384)),
        (2, 288, at(1600, 288)),
        (3, 0, []), (4, 0, []),
        (5, 384, at(1600, 384)),
        (6, 0, []),
        (7, 288, at(1600, 288)),
        (8, 0, []),
    ]),
    # Quit with picture 2 up and come back in a wider window: the
    # autorestored band remembers its picture and redraws it to the new
    # width.
    ("arcturus-autorestore", BLORB,
     [([KEY], {}), (["arrange:1000x700"] + [KEY] * 6, {})], [
        (1, 240, at(800, 240)),
        (2, 180, at(800, 180)),
        (2, UNSEEN, []),
        (2, 225, at(1000, 225)),
        (3, 0, []), (4, 0, []),
        (5, 300, at(1000, 300)),
        (6, 0, []),
        (7, 225, at(1000, 225)),
        (8, 0, []),
    ]),
    # Quit with the band closed: it stays closed.
    ("arcturus-autorestore-closed", BLORB,
     [([KEY] * 3, {}), (["arrange:1000x700"] + [KEY] * 4, {})], [
        (1, 240, at(800, 240)),
        (2, 180, at(800, 180)),
        (3, 0, []),
        (4, 0, []),
        (4, UNSEEN, []),
        (4, 0, []),             # and no picture came back
        (5, 300, at(1000, 300)),
        (6, 0, []),
        (7, 225, at(1000, 225)),
        (8, 0, []),
    ]),
    # Without the ARCI chunk there is no band, and the opcode does nothing.
    ("arcturus-bare-z5", BARE, [([KEY] * 8, {})], None),
]

STEP = re.compile(r"^PRINT .*Step (\d+):")
NEWWIN = re.compile(r"^NEWWIN 5 (\d+) ")
SIZWIN = re.compile(r"^SIZWIN (\d+) .* rect \d+,(\d+)-\d+,(\d+) of ")
DRAW = re.compile(r"^DRAWIMAGE (\d+) .* at (-?\d+),-?\d+ size (\d+)x(\d+) ")


def bands(trace):
    """[(step, band height, draws)] at each event of TRACE, and the lines
    that say the pictures bit."""
    out, draws, bits = [], [], []
    band, height, step = None, 0, 0
    for line in trace.split("\n"):
        if NEWWIN.match(line):
            band = NEWWIN.match(line).group(1)
        elif SIZWIN.match(line) and SIZWIN.match(line).group(1) == band:
            m = SIZWIN.match(line)
            height = int(m.group(3)) - int(m.group(2))
        elif DRAW.match(line) and DRAW.match(line).group(1) == band:
            m = DRAW.match(line)
            draws.append((int(m.group(2)), int(m.group(3)), int(m.group(4))))
        elif STEP.match(line):
            step = int(STEP.match(line).group(1))
        elif line.startswith("=== exit") and not line.startswith(
                "=== exit 0,"):
            out.append(("exit", line))
        elif line.startswith("--- ") and "GRID OVERFLOW" not in line:
            out.append((step, height, draws))
            draws = []
        if "pictures bit" in line:
            bits.append(line)
    return out, bits, band


def check(name, trace, expected):
    """A list of what is wrong with TRACE."""
    got, bits, band = bands(trace)
    problems = []
    if expected is None:
        if band is not None:
            problems.append("a picture window was opened")
        if not any("pictures bit: 0" in b for b in bits):
            problems.append("the pictures bit is set")
        return problems
    if not any("pictures bit: 1" in b for b in bits):
        problems.append("the pictures bit isn't set")
    for index in range(max(len(got), len(expected))):
        g = got[index] if index < len(got) else None
        e = expected[index] if index < len(expected) else None
        if g and e and len(g) == 3 and e[1] is UNSEEN:
            g = (g[0], UNSEEN, g[2])
        if g != e:
            problems.append("event %d: expected %s, got %s" % (index + 1, e, g))
    return problems


def cases():
    """The cases in the form run_v6_traces.py takes them."""
    return [(name, None, story, sessions)
            for name, story, sessions, _ in CASES]


def main():
    import run_v6_traces
    argv = sys.argv[1:]
    build = os.path.join(REPO, "build", "Debug")
    while argv:
        arg = argv.pop(0)
        if arg == "--build" and argv:
            build = argv.pop(0)
        else:
            sys.exit(__doc__)
    work = tempfile.mkdtemp(prefix="arcturus-")
    failed = 0
    try:
        terp = run_v6_traces.stage_app(work, build)
        pictures = os.path.join(work, "pictures")
        os.makedirs(pictures)
        for case, (name, _, _, expected) in zip(cases(), CASES):
            _, trace, _ = run_v6_traces.run_case(
                terp, work, pictures, case)
            problems = check(name, trace, expected)
            print("%-30s %s" % (name, "FAILED" if problems else "ok"))
            for problem in problems:
                print("    " + problem)
            failed += bool(problems)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print("%d of %d cases failed" % (failed, len(CASES)) if failed
          else "all %d cases passed" % len(CASES))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
