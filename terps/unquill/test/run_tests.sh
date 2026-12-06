#!/bin/sh
#
# run_tests.sh -- transcript tests for UnQuill.
#
# The games are copyrighted and are not in git: they go in games/ beside
# this file, which .gitignore leaves out. manifest.tsv pins each one by
# sha256; this script looks for the files, and for each game it finds,
# plays the script from scripts/ with unquill_cli (built by the Makefile
# beside this file), and compares what it printed with the golden
# transcript, goldens/NAME.txt. The transcript prints pictures and glyphs
# as hashes (see ../cli_glk.c).
#
#   run_tests.sh [--update] [folder ...]
#   run_tests.sh --collect folder ...
#
# Folders are searched five levels deep; without any, $UNQUILL_GAMES
# (colon-separated) is used, or games/. Games that are not found are
# skipped. --update rewrites the goldens of the games it finds: read the
# diff (git diff goldens) before committing them.
# --collect copies each pinned game it finds in the folders into games/,
# under its manifest name, and runs nothing.
#
# Each transcript is kept in build/out/NAME.txt (build/ is not in git). A
# failure prints the first lines that differ;
#
#   diff goldens/NAME.txt build/out/NAME.txt
#
# shows the rest.
#
# manifest.tsv columns, tab-separated:
#   name, game file name, its sha256, script (in scripts/)

cd "$(dirname "$0")" || exit 2
here=$(pwd)
manifest=manifest.tsv
tab=$(printf '\t')
# sha256sum starts far faster than shasum, which is a Perl script.
if command -v sha256sum >/dev/null 2>&1; then
	sums() { sha256sum "$@"; }
else
	sums() { shasum -a 256 "$@"; }
fi
sha() { sums "$@" | cut -d' ' -f1; }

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

work=$(mktemp -d "${TMPDIR:-/tmp}/unquill-test.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT

# Every file under the folders, once: the games are picked out by name.
find "$@" -maxdepth 5 -type f 2>/dev/null > "$work/files"

# The pinned game named in a manifest row, if it is under the folders.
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
	grep -v '^#' "$manifest" | while IFS=$tab read -r name file filesum rest; do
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

[ -x ./build/unquill_cli ] || make -s unquill_cli || exit 2
mkdir -p build/out goldens
# Left by earlier versions, which kept a copy of each passing transcript.
rm -f build/out/*.pass.txt

pass=0 fail=0 skip=0
while IFS= read -r line; do
	case "$line" in
	'#'*|'') continue ;;
	esac
	IFS=$tab read -r name file filesum script <<ROW
$line
ROW
	found=$(find_game "$file" "$filesum")
	if [ -z "$found" ]; then
		echo "SKIP $name ($file not found)"
		skip=$((skip + 1))
		continue
	fi
	# A fresh folder each time, for the save file. A game that runs
	# away is stopped at 10 MB of output.
	rm -rf "$work/run" && mkdir "$work/run"
	(cd "$work/run" && ulimit -f 20480 && "$here/build/unquill_cli" "$found" \
		< "$here/scripts/$script" > "$here/build/out/$name.txt" 2>/dev/null)
	golden=goldens/$name.txt
	if [ "$update" = 1 ]; then
		cmp -s "$golden" "build/out/$name.txt" || {
			cp "build/out/$name.txt" "$golden" && echo "UPDATED $name"
		}
	fi
	if cmp -s "$golden" "build/out/$name.txt"; then
		echo "PASS $name"
		pass=$((pass + 1))
	elif [ ! -f "$golden" ]; then
		echo "FAIL $name (no $golden: make it with --update)"
		fail=$((fail + 1))
	else
		echo "FAIL $name (diff $golden build/out/$name.txt)"
		diff "$golden" "build/out/$name.txt" | head -20
		fail=$((fail + 1))
	fi
done < "$manifest"

echo "$pass passed, $fail failed, $skip skipped"
[ "$fail" = 0 ]
