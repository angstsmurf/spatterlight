#!/usr/bin/env python3
"""Reproduce Klaustrophobia's INTER1.EXE / INTER2.EXE save converters.

    klaus_inter.py 1|2 DONE.$AV KEEPME.$AV OUT.$AV

Klaustrophobia (IF Archive games/agt/klaus.zip) is three AGT games.  At the
end of part 1 the player saves as DONE1; INTER1.EXE then merges DONE1.$AV
(a KLAUS1 save) into KEEPME.$AV (a template KLAUS2 save) and writes
START2.$AV, which part 2 restores.  INTER2.EXE does the same with DONE2.$AV,
KEEPME2.$AV and START3.$AV.

The saves are AGT 1.7 text saves (saverest.pa4): one value per CRLF line.
For the big runtime (RUNB) with Klaustrophobia's sizes (rooms 2..299, nouns
300..499, creatures 500..599) every save has 6643 lines:

    1 game file name, 2 .D$$ size, 3 turns, 4 saves, 5 restores,
    6 score adjustment, 7 treasure room, 8 max score, 9 lives,
    10 items carried, 11 items worn, 12 verbose/brief, 13 player location,
    14..269 flags 0..255, 270..320 counters 0..50, 321..371 variables 0..50,
    372..4543 rooms (14 lines each), 4544..6143 nouns (8 lines each:
    open, on, locked, shootable, shots, location, contents, position),
    6144..6643 creatures (5 lines each).

The converters are compiled QuickBASIC.  Found by black-box runs of the real
EXEs in DOSBox on crafted inputs, the output is KEEPME with these lines
replaced by the DONE save's:

    lines 3..13      (turns .. player location; not the file name or size)
    flags            14..20 and 255, and for INTER1 also 81, 242 and 243
    variables        0..6 and 20
    noun locations   for every noun whose DONE location is 1 (carried) or
                     1000 (worn); the noun's other lines stay KEEPME's

Counters, rooms, creatures and every other noun line come from KEEPME.
Values are copied as text, not reformatted; only the noun test reads them as
numbers (VAL: "01", "1000.0" and "1e3" all count).  Every line of both
inputs is read with QuickBASIC's INPUT #, which drops leading and trailing
spaces, so KEEPME's " in the trash " comes out as "in the trash".
"""

import sys

NLINES = 6643
HEADER = range(2, 13)            # 0-based lines 3..13
FLAG0, VAR0 = 13, 320            # 0-based index of flag 0 and variable 0
NOUN0, NOUN_LINES, NNOUNS = 4543, 8, 200
NOUN_LOC = 5                     # location is the 6th line of a noun

FLAGS = {1: list(range(14, 21)) + [81, 242, 243, 255],
         2: list(range(14, 21)) + [255]}
VARS = list(range(0, 7)) + [20]


def qb_input_lines(path):
    """The values INPUT # would read, one per line."""
    data = open(path, 'rb').read()
    lines = data.split(b'\r\n')
    if lines and lines[-1] in (b'', b'\x1a'):
        lines.pop()
    out = []
    for i, line in enumerate(lines):
        if b',' in line or b'"' in line or not line.strip(b' '):
            # INPUT # would split on the comma, take the quotes off, or skip
            # the empty line; AGT saves never have these.
            sys.exit('%s line %d: %r is not handled' % (path, i + 1, line))
        out.append(line.strip(b' '))
    if len(out) != NLINES:
        sys.exit('%s: %d lines, expected %d' % (path, len(out), NLINES))
    return out


def qb_val(s):
    """QuickBASIC VAL for the plain numbers found here."""
    import re
    m = re.match(rb'\s*[-+]?(\d+\.?\d*|\.\d+)([eEdD][-+]?\d+)?', s)
    if not m:
        return 0.0
    return float(m.group(0).replace(b'd', b'e').replace(b'D', b'e'))


def convert(part, done, keep):
    out = list(keep)
    for i in HEADER:
        out[i] = done[i]
    for f in FLAGS[part]:
        out[FLAG0 + f] = done[FLAG0 + f]
    for v in VARS:
        out[VAR0 + v] = done[VAR0 + v]
    for n in range(NNOUNS):
        i = NOUN0 + n * NOUN_LINES + NOUN_LOC
        if qb_val(done[i]) in (1, 1000):
            out[i] = done[i]
    return out


def main():
    if len(sys.argv) != 5 or sys.argv[1] not in ('1', '2'):
        sys.exit(__doc__.split('\n\n')[1])
    part = int(sys.argv[1])
    done = qb_input_lines(sys.argv[2])
    keep = qb_input_lines(sys.argv[3])
    out = convert(part, done, keep)
    with open(sys.argv[4], 'wb') as f:
        f.write(b''.join(x + b'\r\n' for x in out))


if __name__ == '__main__':
    main()
