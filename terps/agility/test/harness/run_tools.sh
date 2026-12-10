#!/bin/sh
# Check the three command-line tools (../../Makefile.tools) against a few
# games of the corpus:
#
#   ./run_tools.sh [games dir]           compare with ../goldens/tools.md5
#   ./run_tools.sh --bless [games dir]   (re)record ../goldens/tools.md5
#
# For each game it records the output of agtout -v and agt_ifid; for a raw
# AGT game also agt2agx's log, the .agx file it writes, and agtout -v of
# that .agx.  The outputs hold game text, so only their MD5 sums are
# committed; on a mismatch the outputs are left in ../build/tools for
# comparing against a build of the previous commit.
#
# Every tool runs with the game's own directory (or a copy of it) as its
# working directory and a bare file name, so no absolute path reaches the
# output.

set -u
here=$(cd "$(dirname "$0")" && pwd)
agt=$(cd "$here/../.." && pwd)

bless=no
if [ "${1:-}" = --bless ]; then bless=yes; shift; fi
G=${1:-"$here/../games"}
SUMS="$here/../goldens/tools.md5"
OUT="$here/../build/tools"

make -s -C "$agt" -f Makefile.tools >/dev/null || exit 1
T="$agt/build"

if [ ! -d "$G" ]; then
    echo "no corpus at $G -- run 'make gamesfetch' (see GAMES.md); skipping"
    exit 0
fi
case $G in /*) ;; *) G=$PWD/$G ;; esac

# Raw AGT games from each loader (DOS classic, Master's Edition, the Atari
# ST and Amiga layouts) and two AGX files.
GAMES='pork/PORK.D$$ pork_me/PORK.D$$ mdthief1/THIEF.D$$ querido/QUERIDO.D$$
st_crusade/CRUSADE.D$$ st_dslayer/HOBBS.D$$ am_crusade/CRUSADE.D$$
am_hugecave/HUGECAVE.D$$ helvera/HELVERA.AGX creatcook/creatcook.agx'

rm -rf "$OUT"; mkdir -p "$OUT"
work=$(mktemp -d "${TMPDIR:-/tmp}/agil_tools.XXXXXX") || exit 1
trap 'rm -rf "$work"' EXIT INT TERM
missing=0

for g in $GAMES; do
    dir=$(dirname "$g"); file=$(basename "$g")
    name=$(printf '%s' "$g" | tr '/$' '__')
    if [ ! -f "$G/$g" ]; then
        echo "missing: $g"; missing=$((missing+1)); continue
    fi
    (cd "$G/$dir" && "$T/agtout" -v "$file") >"$OUT/$name.agtout" 2>&1 ||
        echo "agtout rc=$?" >>"$OUT/$name.agtout"
    (cd "$G/$dir" && "$T/agt_ifid" "$file") >"$OUT/$name.ifid" 2>&1 || true
    case $file in *.AGX|*.agx) continue ;; esac
    rm -rf "$work"/*
    cp "$G/$dir"/* "$work"/
    base=${file%.*}
    (cd "$work" && "$T/agt2agx" "$base" -o out) >"$OUT/$name.agt2agx" 2>&1 ||
        echo "agt2agx rc=$?" >>"$OUT/$name.agt2agx"
    if [ -f "$work/out.agx" ]; then
        cp "$work/out.agx" "$OUT/$name.agx"
        (cd "$work" && "$T/agtout" -v out.agx) >"$OUT/$name.agx.agtout" 2>&1 ||
            echo "agtout rc=$?" >>"$OUT/$name.agx.agtout"
    else
        echo "no agx" >>"$OUT/$name.agt2agx"
    fi
done

sums() { (cd "$OUT" && for f in *; do printf '%s  %s\n' "$(md5 -q "$f" 2>/dev/null || md5sum "$f" | cut -d' ' -f1)" "$f"; done); }

if [ $bless = yes ]; then
    [ $missing -eq 0 ] || { echo "not blessing: $missing game(s) missing"; exit 1; }
    sums >"$SUMS"
    echo "blessed $(wc -l <"$SUMS" | tr -d ' ') tool outputs"
    exit 0
fi

new=$work/sums.new
sums >"$new"
if [ $missing -eq 0 ] && cmp -s "$SUMS" "$new"; then
    echo "tools: $(wc -l <"$new" | tr -d ' ') outputs match"
    exit 0
fi
echo "tools: outputs differ from goldens/tools.md5 (left in build/tools):"
diff "$SUMS" "$new" | sed -n 's/^[<>] [0-9a-f]*  //p' | sort -u | sed 's/^/  /'
exit 1
