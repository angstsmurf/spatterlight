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
# own #classicsave, #classicrestore and #endgame commands (see
# os_glk_headless.c).
#
# The interpreter is ../build/agil_glk: the shipping os_glk.c on CheapGlk with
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
# Every game runs with this directory as its working directory, so the
# #classicsave/#classicrestore files of a multi-part game (see chain_save)
# pass from one part to the next and never land in the source tree.
chain=$(mktemp -d "${TMPDIR:-/tmp}/agil_walkthrough_chain.XXXXXX") || exit 1
trap 'rm -f "$tmpdiff"; rm -rf "$chain"' EXIT INT TERM
pass=0; fail=0; skip=0; last_label=; last_game=; last_wtfile=

transcript() {   # transcript <game> <script>
    (cd "$chain" &&
     sed -e '/^#classic/b' -e '/^#endgame/b' -e '/^#/d' "$2" | "$AGIL_BIN" -u "$1" 2>&1 | head -c 20000000 | sed 1d | cat -s)
}

selected() {   # selected <label>: does --only pick this game?
    [ -z "$only" ] && return 0
    case "$(printf '%s' "$1" | tr '[:upper:]' '[:lower:]')" in
        $only_lc | *"$only_lc"*) return 0 ;;
    esac
    return 1
}

# chain_save <part> <next> <step> <template> <START name> [<later part>...]
#
# Klaustrophobia is three games.  The end of part <step> saves DONE<step>.$AV
# (the script's #classicsave), and the DOS INTER<step>.EXE merged that into
# the author's template save to make the START file the next part restores.
# harness/klaus_inter.py does the same here, in $chain.  If --only skipped
# <part> but picks <next> or one of the later parts, <part> is replayed
# first to get its DONE save.
chain_save() {
    cs_part=$1; cs_next=$2; cs_step=$3; cs_tmpl=$4; cs_out=$5
    shift 5
    cs_want=no
    for cs_p in "$cs_next" "$@"; do
        selected "$cs_p" && cs_want=yes
    done
    [ "$cs_want" = yes ] || return 0
    if [ ! -f "$chain/DONE$cs_step.\$AV" ] && [ "$last_label" = "$cs_part" ] &&
       [ -f "$last_game" ] && [ -f "$last_wtfile" ]; then
        transcript "$last_game" "$last_wtfile" >/dev/null
    fi
    [ -f "$chain/DONE$cs_step.\$AV" ] && [ -f "$G/$cs_tmpl" ] || return 0
    python3 -I "$here/klaus_inter.py" "$cs_step" "$chain/DONE$cs_step.\$AV" \
        "$G/$cs_tmpl" "$chain/$cs_out.\$AV" >/dev/null
}

# play  <label>  <game file under games/>  <title>  <win marker>
play() {
    label=$1; game=$2; title=$3; marker=$4
    wtfile="$GOLD/$title - command script.txt"
    golden="$GOLD/$title - transcript.txt"
    last_label=$label; last_game="$G/$game"; last_wtfile=$wtfile
    selected "$label" || return
    if [ ! -f "$G/$game" ] || [ ! -f "$wtfile" ]; then
        printf '%-14s SKIP (missing files)\n' "$label"; skip=$((skip+1)); return
    fi

    got=$(transcript "$G/$game" "$wtfile")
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

    if [ "$won" != yes ]; then
        printf '%-14s FAIL (win marker)\n' "$label"; fail=$((fail+1)); return
    fi
    if [ "$winonly" = yes ]; then
        printf '%-14s PASS (win marker only)\n' "$label"; pass=$((pass+1)); return
    fi
    if [ ! -f "$golden" ]; then
        printf '%-14s NO TRANSCRIPT (run with --bless)\n' "$label"; fail=$((fail+1)); return
    fi
    if printf '%s\n' "$got" | diff -u "$golden" - > "$tmpdiff" 2>&1; then
        printf '%-14s PASS\n' "$label"; pass=$((pass+1))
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
[ "$fail" -eq 0 ]
