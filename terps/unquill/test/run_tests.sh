#!/bin/sh
#
# run_tests.sh -- transcript tests for UnQuill.
#
# The games are not kept here. manifest.tsv pins each one by sha256; this
# script looks for the files, and for each game it finds, plays the script
# from scripts/ with unquill_cli (built by the Makefile beside this file),
# and compares the sha256 of what it printed with the manifest. The
# transcript prints pictures and glyphs as hashes (see ../cli_glk.c).
#
#   run_tests.sh [--update] [folder ...]
#
# Folders are searched five levels deep; without any, $UNQUILL_GAMES
# (colon-separated) is used, or ~/Downloads. Games that are not found are
# skipped. --update rewrites the transcript hashes in the manifest.
#
# Each transcript is kept in out/NAME.txt. A run that passes also copies it
# to out/NAME.pass.txt, so after a failure
#
#   diff out/NAME.pass.txt out/NAME.txt
#
# shows what changed (out/ is not in git).
#
# manifest.tsv columns, tab-separated:
#   name, game file name, its sha256, script (in scripts/), transcript sha256

cd "$(dirname "$0")" || exit 2
here=$(pwd)
manifest=manifest.tsv
tab=$(printf '\t')
sha() { shasum -a 256 "$@" | cut -d' ' -f1; }

update=0
if [ "$1" = "--update" ]; then
	update=1
	shift
fi
if [ $# -eq 0 ]; then
	if [ -n "$UNQUILL_GAMES" ]; then
		old=$IFS; IFS=:; set -- $UNQUILL_GAMES; IFS=$old
	else
		set -- "$HOME/Downloads"
	fi
fi

[ -x ./unquill_cli ] || make -s unquill_cli || exit 2
mkdir -p out
work=$(mktemp -d "${TMPDIR:-/tmp}/unquill-test.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT

# Every file under the folders, once: the games are picked out by name.
find "$@" -maxdepth 5 -type f 2>/dev/null > "$work/files"

pass=0 fail=0 skip=0
newman=$work/manifest.new
while IFS= read -r line; do
	case "$line" in
	'#'*|'')
		echo "$line" >> "$newman"
		continue ;;
	esac
	IFS=$tab read -r name file filesum script playsum <<ROW
$line
ROW
	found=
	awk -F/ -v want="$file" 'tolower($NF) == tolower(want)' \
		"$work/files" > "$work/candidates"
	while IFS= read -r path; do
		if [ "$(sha "$path")" = "$filesum" ]; then
			found=$path
			break
		fi
	done < "$work/candidates"
	if [ -z "$found" ]; then
		echo "SKIP $name ($file not found)"
		skip=$((skip + 1))
		echo "$line" >> "$newman"
		continue
	fi
	# A fresh folder each time, for the save file. A game that runs
	# away is stopped at 10 MB of output.
	rm -rf "$work/run" && mkdir "$work/run"
	(cd "$work/run" && ulimit -f 20480 && "$here/unquill_cli" "$found" \
		< "$here/scripts/$script" > "$here/out/$name.txt" 2>/dev/null)
	got=$(sha "out/$name.txt")
	if [ "$update" = 1 ]; then
		[ "$got" = "$playsum" ] || echo "UPDATED $name"
		playsum=$got
	fi
	if [ "$got" = "$playsum" ]; then
		echo "PASS $name"
		pass=$((pass + 1))
		cp "out/$name.txt" "out/$name.pass.txt"
	else
		echo "FAIL $name (transcript differs: out/$name.txt)"
		fail=$((fail + 1))
	fi
	printf '%s\t%s\t%s\t%s\t%s\n' "$name" "$file" "$filesum" "$script" "$playsum" >> "$newman"
done < "$manifest"

[ "$update" = 1 ] && cp "$newman" "$manifest"
echo "$pass passed, $fail failed, $skip skipped"
[ "$fail" = 0 ]
