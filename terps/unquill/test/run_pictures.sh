#!/bin/sh
#
# run_pictures.sh -- picture tests for UnQuill: every location picture of a
# Spectrum game, drawn by our code (The Illustrator in ../illustrator.c, De
# Vises Sten's engine in ../vises.c), against the same picture drawn by the
# game's own Z80 code on MAME.
#
#   run_pictures.sh [--update] [folder ...]
#   run_pictures.sh --collect folder ...
#
# The games are found as run_tests.sh finds them: pictures.tsv pins each one
# by name and sha256, and the folders (or $UNQUILL_GAMES, or games/) are
# searched five levels deep. Games that are not found are skipped.
#
# The goldens are pictures/NAME.txt, one line per location with a picture:
# its number and the sha256 of its NNN.scr. They are not in git (pictures/
# is gitignored, like games/): they are made on MAME from the games, which
# are not in git either. A game without a golden gets one when MAME is
# found, and is skipped otherwise. An NNN.scr is a 6912-byte
# Spectrum screen that keeps only the picture band (the top 176 rows for
# The Illustrator, 96 for De Vises Sten) and its attributes; the rest is
# zero. unquill_cli writes them (UNQUILL_CLI_PICTURES, see ../cli_glk.c),
# and mame/mame_pictures.sh makes the same files on MAME.
#
# A run with every golden in place needs only unquill_cli. It keeps our screens in
# out/pictures/NAME/. When a picture differs and MAME is found (see
# mame/mame_pictures.sh), it also draws the game's screens into
# out/pictures/NAME/mame/ and writes out/pictures/NAME/NNN.png for each
# picture that differs: ours, MAME's, and the difference (red: only in ours;
# green: only in MAME's; grey: the attribute differs).
#
# --update remakes every golden on MAME (never from our code): it needs
# MAME, and afterwards it reports where our code differs, as a normal run
# does.
# --collect copies each pinned game it finds in the folders into games/.
#
# pictures.tsv columns, tab-separated: name, game file name, its sha256

cd "$(dirname "$0")" || exit 2
here=$(pwd)
tab=$(printf '\t')
sha() { shasum -a 256 "$@" | cut -d' ' -f1; }

update=0 collect=0
case "$1" in
--update)  update=1;  shift ;;
--collect) collect=1; shift
	   [ $# -gt 0 ] || { echo "usage: $0 --collect folder ..." >&2; exit 2; } ;;
esac
if [ $# -eq 0 ]; then
	if [ -n "$UNQUILL_GAMES" ]; then
		old=$IFS; IFS=:; set -- $UNQUILL_GAMES; IFS=$old
	else
		set -- "$here/games"
	fi
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/unquill-pictures.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT

# Absolute paths, as unquill_cli runs in a folder of its own.
for d in "$@"; do
	case "$d" in /*) ;; *) d=$here/$d ;; esac
	find "$d" -maxdepth 5 -type f 2>/dev/null
done > "$work/files"

find_game() {
	awk -F/ -v want="$1" 'tolower($NF) == tolower(want)' \
		"$work/files" > "$work/candidates"
	while IFS= read -r path; do
		if [ "$(sha "$path")" = "$2" ]; then
			echo "$path"
			return
		fi
	done < "$work/candidates"
}

if [ "$collect" = 1 ]; then
	mkdir -p games
	grep -v '^#' pictures.tsv | while IFS=$tab read -r name file filesum; do
		[ -n "$name" ] || continue
		if [ -f "games/$file" ] && [ "$(sha "games/$file")" = "$filesum" ]; then
			continue
		fi
		path=$(find_game "$file" "$filesum")
		if [ -n "$path" ]; then
			cp "$path" "games/$file" && echo "COPIED $name ($file)"
		else
			echo "MISSING $name ($file)"
		fi
	done
	exit 0
fi

[ -x ./unquill_cli ] || make -s unquill_cli || exit 2

# Is MAME there? (mame_pictures.sh looks for it the same way.)
mame=${MAME:-$(command -v mame || echo "$HOME/mame/mame")}
[ -x "$mame" ] && havemame=1 || havemame=0
if [ "$update" = 1 ] && [ "$havemame" = 0 ]; then
	echo "$0: --update needs MAME (set MAME)" >&2
	exit 2
fi

# The NNN.scr files of a folder as "NNN sha256" lines.
hashes() {
	for f in "$1"/*.scr; do
		[ -f "$f" ] || continue
		b=${f##*/}
		echo "${b%.scr} $(sha "$f")"
	done
}

mkdir -p out/pictures pictures
pass=0 fail=0 skip=0
while IFS=$tab read -r name file filesum; do
	case "$name" in '#'*|'') continue ;; esac
	found=$(find_game "$file" "$filesum")
	if [ -z "$found" ]; then
		echo "SKIP $name ($file not found)"
		skip=$((skip + 1))
		continue
	fi
	dir=out/pictures/$name
	rm -rf "$dir" && mkdir -p "$dir"
	if [ "$update" = 1 ] || [ ! -f "pictures/$name.txt" ]; then
		if [ "$havemame" = 0 ]; then
			echo "SKIP $name (no pictures/$name.txt, and no MAME to make it)"
			skip=$((skip + 1))
			continue
		fi
		mame/mame_pictures.sh "$found" "$dir/mame" 2>/dev/null
		hashes "$dir/mame" > "$work/golden"
		if [ ! -s "$work/golden" ]; then
			echo "FAIL $name (MAME drew no pictures; golden kept)"
			fail=$((fail + 1))
			continue
		fi
		if [ ! -f "pictures/$name.txt" ]; then
			echo "NEW $name"
		elif ! cmp -s "$work/golden" "pictures/$name.txt"; then
			echo "UPDATED $name"
		fi
		cp "$work/golden" "pictures/$name.txt"
	fi
	(cd "$work" && UNQUILL_CLI_PICTURES="$here/$dir" "$here/unquill_cli" \
		"$found" < /dev/null > /dev/null 2>&1)
	hashes "$dir" > "$work/got"
	if cmp -s "$work/got" "pictures/$name.txt"; then
		echo "PASS $name ($(wc -l < "$work/got" | tr -d ' ') pictures)"
		pass=$((pass + 1))
		continue
	fi
	# Which pictures differ, or are only on one side.
	bad=$(sort "$work/got" "pictures/$name.txt" | uniq -u | cut -d' ' -f1 | uniq | tr '\n' ' ')
	echo "FAIL $name (pictures differ: $bad)"
	fail=$((fail + 1))
	[ "$havemame" = 1 ] || continue
	[ -d "$dir/mame" ] || mame/mame_pictures.sh "$found" "$dir/mame" 2>/dev/null
	for n in $bad; do
		if [ -f "$dir/$n.scr" ] && [ -f "$dir/mame/$n.scr" ]; then
			echo "  $n: $(python3 -I mame/scrdiff.py "$dir/$n.scr" \
				"$dir/mame/$n.scr" "$dir/$n.png") ($dir/$n.png)"
		fi
	done
done < pictures.tsv

echo "$pass passed, $fail failed, $skip skipped"
[ "$fail" = 0 ]
