#!/usr/bin/env python3
"""damage_test.py -- damaged .mag, .gfx and .hnt files must be refused or
played, never read or written out of bounds. A damaged .mag may run for
ever, as its program is the game's own; the other two may not.

  damage_test.py MAGTEST FOLDER...

MAGTEST is magtest built with the sanitizers (make -C test damage does
that), and each folder holds the game.mag, game.gfx and game.hnt that
magtest --dump wrote. The damage is the same in every run: files cut short,
and each byte of a header, or of the start of a picture, set to 0 or to 255.
"""

import concurrent.futures
import os
import subprocess
import sys
import tempfile

ARGS = {"mag": [], "gfx": ["--gfxcheck"], "hnt": ["--hints"]}
# The bytes at the start of each file that are damaged one by one. For the
# hints they reach into the first folders.
HEADERS = {"mag": 42, "gfx": 40, "hnt": 120}
# Seconds; a run takes a fraction of one.
TIME_LIMIT = 10


def picture_starts(gfx):
    """Where the first pictures of a MaP2 file start: its index has 16 bytes
    each, a name of 8, the offset and the length."""
    if gfx[:4] != b"MaP2":
        return []
    count = int.from_bytes(gfx[4:6], "big") // 16
    return [int.from_bytes(gfx[14 + 16 * i:18 + 16 * i], "big")
            for i in range(min(count, 2))]


def damages(kind, data):
    size = len(data)
    for cut in sorted({0, 3, 5, 7, 41, 42, 60, size // 2, size - 1}):
        if cut < size:
            yield "cut to %d" % cut, data[:cut]
    places = list(range(min(HEADERS[kind], size)))
    if kind == "gfx":
        for start in picture_starts(data):
            places += range(start, min(start + 60, size))
    for at in places:
        for value in (0, 255):
            if data[at] != value:
                yield "byte %d set to %d" % (at, value), \
                    data[:at] + bytes([value]) + data[at + 1:]


def run(job):
    magtest, folder, kind, what, data = job
    with tempfile.TemporaryDirectory() as tmp:
        files = []
        for k in ARGS:
            path = os.path.join(folder, "game." + k)
            if k == kind:
                path = os.path.join(tmp, "game." + k)
                with open(path, "wb") as f:
                    f.write(data)
            files.append(path)
        try:
            done = subprocess.run(
                [magtest] + ARGS[kind] + files, stdin=subprocess.DEVNULL,
                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, timeout=TIME_LIMIT,
                env=dict(os.environ, UBSAN_OPTIONS="halt_on_error=1"))
        except subprocess.TimeoutExpired:
            if kind == "mag":
                return None
            return "%s: game.%s, %s: does not end" % (folder, kind, what)
    text = done.stderr.decode("latin-1")
    if done.returncode < 0 or "Sanitizer" in text or "runtime error" in text:
        lines = [l for l in text.splitlines() if "ERROR" in l or "error:" in l]
        return "%s: game.%s, %s: %s" % (folder, kind, what,
                                        lines[0] if lines else "crashed")
    return None


def main():
    magtest = os.path.abspath(sys.argv[1])
    jobs = []
    for folder in sys.argv[2:]:
        for kind in ARGS:
            path = os.path.join(folder, "game." + kind)
            if os.path.exists(path):
                with open(path, "rb") as f:
                    data = f.read()
                jobs += [(magtest, folder, kind, what, bad)
                         for what, bad in damages(kind, data)]
    workers = max(1, (os.cpu_count() or 4) - 1)
    with concurrent.futures.ThreadPoolExecutor(workers) as pool:
        failures = [r for r in pool.map(run, jobs) if r]
    for line in failures:
        print("FAIL", line)
    print("damage_test: %d damaged files, %d failures" % (len(jobs), len(failures)))
    return 1 if failures or not jobs else 0


sys.exit(main())
