#!/usr/bin/env python3
"""stdisk.py -- list or extract files from an Atari ST floppy image.

    python3 -I stdisk.py list IMAGE
    python3 -I stdisk.py extract IMAGE MEMBER OUTFILE

IMAGE is a .msa (Magic Shadow Archiver) image or a raw .st sector dump, or a
.zip holding exactly one of them (as AtariMania ships its dumps).  MEMBER is
a path inside the disk such as GAME.D$$ or ADVENTUR/GAME.D$$, matched without
regard to case.  Only the standard library is used, so fetch_games.sh needs
no disk tools beyond python3.

MSA: a 10-byte big-endian header (0x0E0F, sectors per track, sides - 1,
first track, last track), then per track and side a 16-bit length and that
many bytes: raw if the length is a whole track, else run-length coded with
0xE5 byte count16 for a run.  The decoded image is a FAT12 disk.
"""

import io
import struct
import sys
import zipfile


def read_image(path):
    data = open(path, 'rb').read()
    if data[:2] == b'PK':
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            names = [n for n in z.namelist()
                     if n.lower().endswith(('.msa', '.st'))]
            if len(names) != 1:
                raise SystemExit('stdisk: %s: want one .msa/.st, found %r'
                                 % (path, names))
            data = z.read(names[0])
    if data[:2] == b'\x0e\x0f':
        return unmsa(data)
    return data


def unmsa(data):
    _, spt, sides, first, last = struct.unpack('>5H', data[:10])
    sides += 1
    tracklen = spt * 512
    out = bytearray(first * sides * tracklen)
    p = 10
    for _ in range((last - first + 1) * sides):
        n, = struct.unpack('>H', data[p:p + 2])
        p += 2
        chunk = data[p:p + n]
        p += n
        if n == tracklen:
            out += chunk
            continue
        t = bytearray()
        i = 0
        while i < len(chunk):
            if chunk[i] == 0xE5:
                b = chunk[i + 1]
                cnt, = struct.unpack('>H', chunk[i + 2:i + 4])
                t += bytes([b]) * cnt
                i += 4
            else:
                t.append(chunk[i])
                i += 1
        if len(t) != tracklen:
            raise SystemExit('stdisk: bad MSA track (%d bytes)' % len(t))
        out += t
    return bytes(out)


class Fat12:
    def __init__(self, img):
        self.img = img
        (self.bps, self.spc, res, nfats, self.nroot, _, _, self.spf) = \
            struct.unpack('<HBHBHHBH', img[11:24])
        # Some ST formatters write 0 reserved sectors; TOS always reserves
        # the boot sector, so 0 means 1.
        res = max(res, 1)
        self.fat = img[res * self.bps:(res + self.spf) * self.bps]
        self.root = (res + nfats * self.spf) * self.bps
        self.data = self.root + self.nroot * 32

    def next(self, c):
        o = c * 3 // 2
        v = self.fat[o] | (self.fat[o + 1] << 8)
        return (v >> 4) if c & 1 else (v & 0xFFF)

    def chain(self, c):
        csize = self.bps * self.spc
        out = bytearray()
        seen = set()
        while 2 <= c < 0xFF0 and c not in seen:
            seen.add(c)
            o = self.data + (c - 2) * csize
            out += self.img[o:o + csize]
            c = self.next(c)
        return bytes(out)

    def entries(self, raw):
        for i in range(0, len(raw) - 31, 32):
            e = raw[i:i + 32]
            if e[0] == 0:
                break
            if e[0] == 0xE5 or e[11] & 0x08:  # deleted or volume label
                continue
            name = e[:8].decode('latin-1').rstrip()
            ext = e[8:11].decode('latin-1').rstrip()
            if name in ('.', '..'):
                continue
            full = name + ('.' + ext if ext else '')
            clus, size = struct.unpack('<HI', e[26:32])
            yield full, bool(e[11] & 0x10), clus, size

    def walk(self, raw=None, prefix=''):
        if raw is None:
            raw = self.img[self.root:self.data]
        for name, isdir, clus, size in self.entries(raw):
            path = prefix + name
            if isdir:
                yield from self.walk(self.chain(clus), path + '/')
            else:
                yield path, clus, size

    def read(self, clus, size):
        return self.chain(clus)[:size]


def main(argv):
    if len(argv) < 3 or argv[1] not in ('list', 'extract'):
        raise SystemExit(__doc__)
    fs = Fat12(read_image(argv[2]))
    if argv[1] == 'list':
        for path, _, size in fs.walk():
            print('%8d  %s' % (size, path))
        return 0
    want = argv[3].upper()
    for path, clus, size in fs.walk():
        if path.upper() == want:
            with open(argv[4], 'wb') as f:
                f.write(fs.read(clus, size))
            return 0
    sys.stderr.write('stdisk: %s: no member %s\n' % (argv[2], argv[3]))
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
