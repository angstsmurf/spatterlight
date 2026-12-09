#!/bin/sh
# Play the AGT corpus against our winning walkthroughs and print a PASS/FAIL
# table.  The games are copyrighted, so they are kept local-only in ../games
# (gitignored; see ../GAMES.md and ../fetch_games.sh).
#
#   ./run_walkthroughs.sh [games dir]
#   ./run_walkthroughs.sh --bless [games dir]     (re)record the transcripts
#   ./run_walkthroughs.sh --win-only [games dir]  win markers only, no diffing
#   ./run_walkthroughs.sh --only <pattern> [...]  play just the games whose label
#                                                 matches (case-insensitive
#                                                 substring, or a shell glob);
#                                                 combines with --bless
#
# Each game is checked twice over: the win marker has to appear, *and* the
# whole transcript has to match "<title> - transcript.txt" in ../goldens byte
# for byte.  The marker alone is a weak test -- an engine change that garbles
# every room description still ends the game.
#
# Both files of each pair are ours: every "<title> - command script.txt" was
# derived here from the game, and the transcript beside it is what AGiliTy
# prints when it replays that script.  Nothing in ../goldens reproduces anyone
# else's walkthrough, which is what lets them be committed while the games
# cannot be.
#
# Command scripts: one line per input request, exactly as Spatterlight's
# "Read command script" feeds them.  A key request ("Press any key", the
# <I>nstructions menu, a yes/no question) takes one line and uses its first
# character, so an empty line is a bare Return.  Lines starting with "#" are
# comments and are dropped before the script is played, except the harness's
# own #classicsave and #classicrestore commands (see os_glk_headless.c).
#
# The interpreter is ../build/agil_glk: the shipping Glk port on CheapGlk with
# gli_determinism set, so get_random() draws from erkyrath_random() seeded
# 1234 -- the same stream the Spatterlight build draws in testing mode.  The
# transcript drops CheapGlk's one-line banner and squeezes runs of blank lines
# (screen clears print a screenful of them).

set -u
here=$(cd "$(dirname "$0")" && pwd)

bless=no; winonly=no; only=
while [ $# -gt 0 ]; do
    case "$1" in
        --bless)    bless=yes; shift ;;
        --win-only) winonly=yes; shift ;;
        --only)     only=$2; shift 2 ;;
        *)          break ;;
    esac
done
only_lc=$(printf '%s' "$only" | tr '[:upper:]' '[:lower:]')

G=${1:-"$here/../games"}
GOLD="$here/../goldens"

if [ -z "${AGIL_BIN:-}" ]; then
    make -C "$here/.." >/dev/null || exit 1
    AGIL_BIN="$here/../build/agil_glk"
fi

if [ ! -d "$G" ]; then
    echo "no corpus at $G -- run 'make gamesfetch' (see GAMES.md); skipping"
    exit 0
fi

case $G in /*) ;; *) G=$PWD/$G ;; esac   # the games run in $chain

tmpdiff=${TMPDIR:-/tmp}/agil_walkthrough_diff.$$
# Every game runs with this directory as its working directory, so the files
# a game writes -- #classicsave files, and the part file Klaustrophobia keeps
# from one part to the next (klaus.c) -- never land in the source tree.
chain=$(mktemp -d "${TMPDIR:-/tmp}/agil_walkthrough_chain.XXXXXX") || exit 1
trap 'rm -f "$tmpdiff"; rm -rf "$chain"' EXIT INT TERM
pass=0; fail=0; skip=0
nwon=0; npartial=0; nnowin=0   # games run, by status field

transcript() {   # transcript <game> <script>
    (cd "$chain" &&
     sed -e '/^#classic/b' -e '/^#/d' "$2" | "$AGIL_BIN" -u "$1" 2>&1 | head -c 20000000 | sed 1d | cat -s)
}

selected() {   # selected <label>: does --only pick this game?
    [ -z "$only" ] && return 0
    case "$(printf '%s' "$1" | tr '[:upper:]' '[:lower:]')" in
        $only_lc | *"$only_lc"*) return 0 ;;
    esac
    return 1
}

# patched  <folder under games/>  <file in it>  <offset>...
# Copies the folder into $chain/<folder>-fixed and writes the byte 25 at
# each (0-based) offset of the file there: a game with a known fault, set
# right without keeping a second copy of it.  Prints nothing; the copy is
# simply missing when the game is.
patched() {
    pf=$1; pfile=$2; shift 2
    [ -f "$G/$pf/$pfile" ] || return 0
    rm -rf "$chain/$pf-fixed"
    cp -R "$G/$pf" "$chain/$pf-fixed" || return 0
    for off; do
        printf '\031' | dd of="$chain/$pf-fixed/$pfile" bs=1 seek="$off" conv=notrunc 2>/dev/null
    done
}

# play  <label>  <game file under games/, or an absolute path>  <title>  <win marker>  <status>  [<script title>]
# The optional <script title> plays another game's command script: another
# release of the same game that the same commands win.  The transcript is
# still the release's own, "<title> - transcript.txt".
play() {
    label=$1; game=$2; title=$3; marker=$4; status=$5; script=${6:-$3}
    case $status in
        WON|WON\ *|PARTIAL|PARTIAL\ *|NOWIN|NOWIN\ *) ;;
        *) printf '%-14s FAIL (bad status field: %s)\n' "$label" "$status"; fail=$((fail+1)); return ;;
    esac
    wtfile="$GOLD/$script - command script.txt"
    golden="$GOLD/$title - transcript.txt"
    selected "$label" || return
    case $game in /*) ;; *) game=$G/$game ;; esac   # patched copies are absolute
    if [ ! -f "$game" ] || [ ! -f "$wtfile" ]; then
        printf '%-14s SKIP (missing files)\n' "$label"; skip=$((skip+1)); return
    fi

    got=$(transcript "$game" "$wtfile")
    won=no
    printf '%s\n' "$got" | grep -F -- "$marker" >/dev/null && won=yes

    if [ "$bless" = yes ]; then
        if [ "$winonly" = yes ]; then
            printf '%-14s skipped (--win-only)\n' "$label"
        elif [ "$won" != yes ]; then
            printf '%-14s NOT BLESSED (the win marker never appeared)\n' "$label"
        else
            printf '%s\n' "$got" > "$golden"
            printf '%-14s BLESSED\n' "$label"
        fi
        return
    fi

    case $status in
        WON*) nwon=$((nwon+1)) ;; PARTIAL*) npartial=$((npartial+1)) ;; NOWIN*) nnowin=$((nnowin+1)) ;;
    esac
    if [ "$won" != yes ]; then
        printf '%-14s FAIL (win marker)\n' "$label"; fail=$((fail+1)); return
    fi
    if [ "$winonly" = yes ]; then
        printf '%-14s PASS (win marker only)  %s\n' "$label" "$status"; pass=$((pass+1)); return
    fi
    if [ ! -f "$golden" ]; then
        printf '%-14s NO TRANSCRIPT (run with --bless)\n' "$label"; fail=$((fail+1)); return
    fi
    if printf '%s\n' "$got" | diff -u "$golden" - > "$tmpdiff" 2>&1; then
        printf '%-14s PASS  %s\n' "$label" "$status"; pass=$((pass+1))
    else
        printf '%-14s FAIL (transcript, %s lines differ)\n' \
            "$label" "$(grep -c '^[-+][^-+]' "$tmpdiff")"
        fail=$((fail+1))
        sed -n '3,40p' "$tmpdiff" | sed 's/^/    /'
    fi
}

. "$here/games.sh"

[ "$bless" = yes ] && exit 0
printf '\n%d passed, %d failed, %d skipped\n' "$pass" "$fail" "$skip"
printf '(games run: %d WON, %d PARTIAL, %d NOWIN)\n' "$nwon" "$npartial" "$nnowin"
[ "$fail" -eq 0 ]
