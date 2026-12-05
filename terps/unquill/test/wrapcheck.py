#!/usr/bin/env python3
"""wrapcheck.py -- find text the reflowing got wrong.

UnQuill joins the rows of the Spectrum's (or CPC's, C64's) screen back into
paragraphs (opch32 in ../output.c): a word that ends at the last column has
a space added after it, as the screen showed the next word on the next row,
and a row padded with spaces may end its line. Where the column count is
off, or the game laid its text out otherwise, words come out split ("WOO
DEN") or glued together, or a line ends in mid-sentence.

    WALK_RAWLOG=DIR ./run_walkthroughs.sh
    ./wrapcheck.py DIR [NAME ...]

compares each DIR/NAME.raw, the game's text as it printed it (column and
code point a line, see raw_log in ../output.c), with out/walk/NAME.txt, and
lists, for each place where the two differ in their spaces:

  SPLIT  a space was added at the row's end inside what, joined, is a
         word in /usr/share/dict/words, when its parts are not both words
         (in the dictionary or the game's text): edge_words in ../output.c
         lists those that are;
  GLUE   a space or line end the game printed is gone, but for one after
         a hyphen at the row's end, as a word broken there is joined;
  BREAK  a line end was added in mid-sentence, before a word that does not
         start with a capital letter (with -b, every added line end), but
         not in text printed laid out as the screen, row by row.

A kind ends in /screen in text printed laid out as the screen.

Each with the game's text around it, the transcript's, the column the character before was
printed at, and its line in the transcript.
"""

import os
import re
import sys

ALIGN = 8  # characters that must match to pick up after skipped text
REACH = 400  # how far on in the transcript to look for them


def load_words():
    words = set()
    try:
        with open("/usr/share/dict/words") as f:
            for w in f:
                words.add(w.strip().lower())
    except OSError:
        pass
    return words


DICT = load_words()


def read_raw(path):
    """[(column, char, laid out as the screen)] and the header's columns
    and runner_wraps."""
    out = []
    cols, wraps = 32, 0
    begin = 0
    with open(path, "rb") as f:
        for line in f:
            if line.startswith(b"#"):
                p = line.split()
                if p[1] == b"begin":
                    begin = len(out)
                elif p[1] == b"screen":
                    for i in range(begin, len(out)):
                        out[i] = (out[i][0], out[i][1], True)
                else:
                    cols, wraps = int(p[1]), int(p[2])
                continue
            p = line.split()
            if len(p) != 2:
                continue
            out.append((int(p[0]), chr(int(p[1])), False))
    return out, cols, wraps


def is_space(c):
    return c in " \n\t\r\x08\xa0"


def nonspace(seq):
    """The characters but white space, each with its index in seq."""
    return [(i, c) for i, c in enumerate(seq) if not is_space(c)]


def align(raw_ns, txt, txt_ns):
    """For each of raw_ns's characters, its index in txt, or -1."""
    tstr = "".join(c for _, c in txt_ns)
    rstr = "".join(c for _, c in raw_ns)
    where = [-1] * len(raw_ns)
    r = t = 0
    while r < len(rstr) and t < len(tstr):
        if rstr[r] == tstr[t]:
            where[r] = t
            r += 1
            t += 1
            continue
        # text that isn't the game's (a command, a note): find the game's
        # next characters further on
        k = tstr.find(rstr[r:r + ALIGN], t, t + REACH)
        if k < 0:
            r += 1  # the game's character isn't there: skip it
            continue
        t = k
    return [txt_ns[w][0] if w >= 0 else -1 for w in where]


WORD = re.compile(r"[A-Za-z']+")


def word_at(s, i, back):
    """The letters of s running back from i (back) or on from i."""
    if back:
        j = i
        while j >= 0 and s[j].isalpha():
            j -= 1
        return s[j + 1:i + 1]
    j = i
    while j < len(s) and s[j].isalpha():
        j += 1
    return s[i:j]


def known(w, game):
    w = w.lower()
    return w in DICT or w in game or (w.endswith("s") and w[:-1] in DICT)


def check(name, rawdir, every_break):
    rawpath = os.path.join(rawdir, name + ".raw")
    txtpath = os.path.join("out", "walk", name + ".txt")
    if not os.path.exists(rawpath) or not os.path.exists(txtpath):
        return []
    raw, cols, wraps = read_raw(rawpath)
    with open(txtpath, encoding="utf-8", errors="replace") as f:
        txt = f.read()
    rchars = "".join(c for _, c, _ in raw)
    game = set(w.lower() for w in WORD.findall(rchars))
    raw_ns = nonspace(rchars)
    txt_ns = nonspace(txt)
    at = align(raw_ns, txt, txt_ns)
    found = []
    seen = set()
    for k in range(len(raw_ns) - 1):
        a, b = at[k], at[k + 1]
        if a < 0 or b < 0 or b <= a:
            continue
        tgap = txt[a + 1:b]
        if tgap and not all(is_space(c) for c in tgap):
            continue  # other text between
        ri, rj = raw_ns[k][0], raw_ns[k + 1][0]
        rgap = rchars[ri + 1:rj]
        rsp = any(c in " \n" for c in rgap)
        tsp = bool(tgap)
        col, _, screen = raw[ri]
        kind = None
        if tsp and not rsp and col == cols - 1:
            left = word_at(rchars, ri, True)
            right = word_at(rchars, rj, False)
            if left and right:
                joined = left + right
                if known(joined, set()) and not (
                        known(left, game) and known(right, game)):
                    kind = "SPLIT"
        elif rsp and not tsp and not (rchars[ri] == "-"
                                      and col >= cols - 2):
            kind = "GLUE"
        elif "\n" in tgap and "\n" not in rgap and not screen:
            nxt = rchars[rj]
            prev = rchars[ri]
            if every_break or (prev not in ".!?:" and not nxt.isupper()
                               and nxt.isalpha()):
                kind = "BREAK"
        if not kind:
            continue
        ctx = (rchars[max(0, ri - 30):ri + 1] + "|" +
               rchars[ri + 1:rj + 30]).replace("\n", "/")
        key = (kind, ctx)
        if key in seen:
            continue
        seen.add(key)
        line = txt.count("\n", 0, a) + 1
        tctx = (txt[max(0, a - 30):a + 1] + "|" +
                txt[a + 1:b + 30]).replace("\n", "/")
        found.append((name, kind + ("/screen" if screen else ""), col,
                      line, ctx, tctx))
    return found


def main():
    args = sys.argv[1:]
    every = "-b" in args
    args = [a for a in args if a != "-b"]
    if not args:
        print(__doc__)
        return 2
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    rawdir = os.path.abspath(args[0])
    names = args[1:] or sorted(n[:-4] for n in os.listdir(rawdir)
                               if n.endswith(".raw"))
    total = 0
    for name in names:
        for name_, kind, col, line, ctx, tctx in check(name, rawdir, every):
            print(f"{kind}\t{name_}\t{line}\tcol {col}\t{ctx}\t{tctx}")
            total += 1
    print(f"{total} found", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
