#!/bin/sh
#
# loadsave.sh GAME SAVE FOLDER [COMMAND...] -- load a position UnQuill saved
# into the game's own code on MAME's 48K Spectrum, type the commands, and
# leave the screen after the load and after each command in FOLDER as
# NN.scr and NN.png, to set beside what UnQuill prints from the same save.
#
# GAME is a .z80 snapshot, or a .tzx or .tap tape. SAVE is a file UnQuill
# saved: it starts with the tape block the original SAVE writes (see
# savegame() in ../../playgame.c), which is all the original reads.
#
# $UQ_ENTERS  keys pressed to get past the title pages (default 6)
# $UQ_LOAD    the game's word for LOAD (default load)
# $MAME, $MAME_ROMPATH  as for mame_pictures.sh

[ $# -ge 3 ] || { echo "usage: $0 GAME SAVE FOLDER [COMMAND...]" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
case "$1" in /*) game=$1 ;; *) game=$(pwd)/$1 ;; esac
save=$2
mkdir -p "$3" && out=$(cd "$3" && pwd) || exit 2

mame=${MAME:-$(command -v mame || echo "$HOME/mame/mame")}
[ -x "$mame" ] || { echo "$0: no MAME (set MAME)" >&2; exit 2; }
rompath=${MAME_ROMPATH:-$(dirname "$mame")/roms}

work=$(mktemp -d "${TMPDIR:-/tmp}/unquill-mame.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT

# A .tap block is its length, low byte first, then that many bytes: the save
# begins 02 01, then 258 bytes of flag, state and checksum.
head -c 260 "$save" > "$work/save.tap" || exit 2
if [ "$(wc -c < "$work/save.tap")" -ne 260 ] ||
   [ "$(od -An -tx1 -N2 "$work/save.tap" | tr -d ' ')" != 0201 ]; then
	echo "$0: $save: not a Spectrum position saved by UnQuill" >&2
	exit 2
fi

ext=$(echo "${game##*.}" | tr 'A-Z' 'a-z')
case "$ext" in
z80)
	python3 -I "$here/z80fix.py" "$game" "$work/game.z80" && game=$work/game.z80
	load=-dump ;;
tzx|tap)
	load=-cass UQ_TAPE=1; export UQ_TAPE ;;
*)
	echo "$0: $game: not a .z80 snapshot, or a .tzx or .tap" >&2
	exit 2 ;;
esac
shift 3
: > "$work/commands"
[ $# -eq 0 ] || printf '%s\n' "$@" > "$work/commands"

limit=
command -v timeout > /dev/null && limit="timeout 900"

cd "$work" || exit 2
UQ_OUT=$out UQ_SAVE_TAP=$work/save.tap UQ_COMMANDS=$work/commands \
	$limit "$mame" spectrum -rompath "$rompath" $load "$game" \
	-debug -debugger none -video none -sound none -nothrottle \
	-skip_gameinfo -nonvram_save -autoboot_script "$here/loadsave.lua" \
	2>&1 | grep "^loadsave.lua:" >&2
ls "$out"/*.scr > /dev/null 2>&1 || exit 1
python3 -I "$here/scr2png.py" "$out"/*.scr
