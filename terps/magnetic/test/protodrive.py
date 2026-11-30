"""protodrive.py -- glkdrive, also logging the whole protocol stream.

  python3 protodrive.py LOG glkdrive-arguments...

Runs ../../scarier/test/glkdrive.py with the given arguments and writes every
message the terp sends to the app to LOG, one per line: the command number,
its five arguments and its payload in hex. Two builds driven by the same
script should write the same LOG; appcheck.sh compares them.

The items window writes its icons to a temporary file with a random name
and names the image after a hash of that path, so FINDIMAGE and LOADIMAGE
are logged with a sequence number for the image and the sha256 of the
file's contents instead.
"""

import binascii
import hashlib
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                "..", "..", "scarier", "test"))
import glkdrive  # noqa: E402

out = open(sys.argv.pop(1), "w")
images = {}
original = glkdrive.Driver.dispatch


def dispatch(self, cmd, a1, a2, a3, a4, a5, payload):
    image, logged = a1, payload
    if cmd in (glkdrive.FINDIMAGE, glkdrive.LOADIMAGE):
        image = images.setdefault(a1, "IMG%d" % len(images))
        if payload:
            path = payload.rstrip(b"\0").decode("utf-8", "replace")
            try:
                with open(path, "rb") as f:
                    logged = hashlib.sha256(f.read()).hexdigest().encode()
            except OSError:
                logged = b"unreadable"
    out.write("%d %s %d %d %d %d %s\n" % (cmd, image, a2, a3, a4, a5,
                                          binascii.hexlify(logged).decode()))
    return original(self, cmd, a1, a2, a3, a4, a5, payload)


glkdrive.Driver.dispatch = dispatch
glkdrive.main()
out.close()
