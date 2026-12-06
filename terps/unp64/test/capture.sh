#!/bin/sh
# Take the samples for the regression tests from the game images of the Scott
# and Taylor test suites and the UnQuill corpus: build their probes with
# capture_unp64.c in the place of unp64.c, run the suites, and keep every
# program unp64() was handed in samples/. See README.md.
#
#   sh capture.sh
#
# The probes of the two suites are rebuilt afterwards, without the capture.

set -e
HERE=$(cd "$(dirname "$0")" && pwd)
TERPS=$(cd "$HERE/../.." && pwd)
BUILD="$HERE/build"
SAMPLES="$HERE/samples"
mkdir -p "$SAMPLES"

# $1 = interpreter directory, $2 = probe, as its path in that directory,
# $3... = the command that runs the suite
capture() {
    dir="$TERPS/$1"; probe="$2"; shift 2
    obj="$BUILD/capture_$(basename "$probe")"
    mkdir -p "$obj"
    # An unp64.o newer than unp64.c, so that make leaves it alone.
    make -s -C "$dir" -f Makefile.headless OBJDIR="$obj" "$obj/6502_emu.o"
    cc -O0 -g -w -I"$HERE/.." -c "$HERE/capture_unp64.c" -o "$obj/unp64.o"
    rm -f "$dir/$probe"
    make -s -C "$dir" -f Makefile.headless OBJDIR="$obj" "$probe"
    (cd "$dir" && UNP64_CAPTURE_DIR="$SAMPLES" "$@") || true
    rm -f "$dir/$probe"
    make -s -C "$dir" -f Makefile.headless "$probe"
}

capture scott build/scott_format_probe python3 test/formats/run_format_tests.py
capture taylor taylor_image_probe python3 ../common_imagetest/run_image_tests.py test/images ./taylor_image_probe

# UnQuill: every C64 tape and disk image of its corpus (test/games, also
# git-ignored), loaded and quit at once. Its test Makefile builds unp64 into
# obj/; the capture build is linked by hand from those objects.
UQ="$TERPS/unquill/test"
if [ -d "$UQ/games" ]; then
    make -s -C "$UQ" unquill_cli
    obj="$BUILD/capture_unquill"
    mkdir -p "$obj"
    cc -O0 -g -w -I"$HERE/.." -c "$HERE/capture_unp64.c" -o "$obj/unp64.o"
    cc -o "$obj/unquill_cli" $(ls "$UQ"/build/obj/*.o | grep -v '/unp64\.o$') "$obj/unp64.o"
    find "$UQ/games" -type f \( -iname '*.t64' -o -iname '*.d64' \) | while IFS= read -r f; do
        printf 'quit\ny\nn\n' | UNP64_CAPTURE_DIR="$SAMPLES" "$obj/unquill_cli" "$f" >/dev/null 2>&1 || true
    done
fi

# One line per sample: the images it was seen in.
sort -u "$SAMPLES/log.tsv" > "$SAMPLES/log.sorted" && mv "$SAMPLES/log.sorted" "$SAMPLES/log.tsv"
echo "$(ls "$SAMPLES"/*.prg | wc -l | tr -d ' ') samples in $SAMPLES"
