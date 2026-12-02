#!/bin/sh
#
# mame_pictures.sh GAME FOLDER -- the location pictures of a Spectrum Quill
# game (a .z80 or .sna snapshot, or a .tzx or .tap tape), as the game's own code draws them on
# MAME's Spectrum, written to FOLDER as NNN.scr (see pictures.lua beside
# this file). ../run_pictures.sh --update makes its goldens with it.
#
# MAME is $MAME, or mame on the PATH, or ~/mame/mame; it needs its
# spectrum ROMs (spectrum.zip, and spec128.zip for 128K snapshots), which
# it looks for in a roms folder beside it unless $MAME_ROMPATH says where.
# A run takes a few seconds to a few minutes of real time, and is stopped
# after 15 minutes (if timeout(1) is there).

[ $# -eq 2 ] || { echo "usage: $0 GAME FOLDER" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
case "$1" in /*) game=$1 ;; *) game=$(pwd)/$1 ;; esac
mkdir -p "$2" && out=$(cd "$2" && pwd) || exit 2

mame=${MAME:-$(command -v mame || echo "$HOME/mame/mame")}
[ -x "$mame" ] || { echo "$0: no MAME (set MAME)" >&2; exit 2; }
rompath=${MAME_ROMPATH:-$(dirname "$mame")/roms}

work=$(mktemp -d "${TMPDIR:-/tmp}/unquill-mame.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT

# The machine the snapshot was saved on: a .z80 says in its header (version
# 2 hardware 3 or 4, version 3 hardware 4 to 6 are 128K machines), a .sna by
# its size.
machine=spectrum
ext=$(echo "${game##*.}" | tr 'A-Z' 'a-z')
case "$ext" in
z80)
	set -- $(od -An -tu1 -j6 -N2 "$game") $(od -An -tu1 -j30 -N1 "$game") \
		$(od -An -tu1 -j34 -N1 "$game")
	if [ "$1$2" != 00 ]; then :
	elif [ "$3" = 23 ] && [ "$4" -ge 3 ] && [ "$4" -le 4 ]; then machine=spec128
	elif [ "$3" != 23 ] && [ "$4" -ge 4 ] && [ "$4" -le 6 ]; then machine=spec128
	fi
	# MAME takes the snapshot by its extension
	python3 -I "$here/z80fix.py" "$game" "$work/game.z80" && game=$work/game.z80
	;;
sna)
	[ "$(wc -c < "$game")" -gt 49179 ] && machine=spec128 ;;
tzx|tap)
	# loaded with LOAD "" on a 48K Spectrum; pictures.lua plays the tape
	load=-cass UQ_PIC_TAPE=1; export UQ_PIC_TAPE ;;
*)
	echo "$0: $game: not a .z80 or .sna snapshot, or a .tzx or .tap" >&2
	exit 2 ;;
esac

# A Lua error leaves MAME stopped in its debugger for ever.
limit=
command -v timeout > /dev/null && limit="timeout 900"

cd "$work" || exit 2
UQ_PIC_OUT=$out $limit "$mame" "$machine" -rompath "$rompath" ${load:--dump} "$game" \
	-debug -debugger none -video none -sound none -nothrottle \
	-skip_gameinfo -nonvram_save -autoboot_script "$here/pictures.lua" \
	2>&1 | grep "^pictures.lua:" >&2
ls "$out" | grep -q '\.scr$'
