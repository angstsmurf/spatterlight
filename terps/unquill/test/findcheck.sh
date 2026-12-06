#!/bin/sh
#
# findcheck.sh -- what the loaders make of every game file in the corpus.
#
# For each file under the folders with a game file's extension (.sna,
# .z80, .tzx, .tap, .t64, .d64, .cdt, .dsk, .mgt, .trd), this runs
# `unquill_cli -i`, which prints for each part on the tape or disk the
# machine, the memory loaded (with an FNV-1a hash of it by address), the
# database header, the runner's traits and the loading screen's hash;
# then, for each part, `unquill_cli -t -p N`, whose dump of the tables and
# texts is kept as a sha256. A file the loader rejects gives its error.
#
# The result, one block per distinct file (by sha256, so it doesn't
# matter where the file is), is compared with findcheck.txt. It is meant
# to pin what the loader refactors (TODO-refactor.md §1-§3) must not
# change, and is much faster than the walkthroughs.
#
#   findcheck.sh [--update] [folder ...]
#
# Folders are searched eight levels deep; without any, $UNQUILL_GAMES
# (colon-separated) is used, or games/ and games-nonquill/. --update
# rewrites findcheck.txt from the files found. Files in findcheck.txt
# that aren't found are counted as missing, not as failures.
#
# The last run's blocks are in build/out/findcheck.txt; a failure prints
# the first lines that differ.

cd "$(dirname "$0")" || exit 2
here=$(pwd)
if command -v sha256sum >/dev/null 2>&1; then
	sums() { sha256sum "$@"; }
else
	sums() { shasum -a 256 "$@"; }
fi

# One file: its block, on stdout. Run by xargs, side by side.
if [ "$1" = "--file" ]; then
	sum=$2 file=$3 rel=$4
	cli=$here/build/unquill_cli
	run() {
		(ulimit -t 20 -f 20480
		 UNQUILL_CLI_NOECHO=1 "$cli" "$@" < /dev/null 2>&1) |
			awk -v f="$file" -v r="$rel" '{
				while ((i = index($0, f)) > 0)
					$0 = substr($0, 1, i - 1) r substr($0, i + length(f))
				print }'
	}
	echo "$sum $rel"
	run -i "$file" | grep -v '^$' | sed 's/^/  /' > "$work/$sum"
	cat "$work/$sum"
	parts=$(sed -n 's/^  part [0-9]*\/\([0-9]*\) .*/\1/p' "$work/$sum" | head -1)
	n=1
	while [ -n "$parts" ] && [ "$n" -le "$parts" ]; do
		echo "  dump $n $(run -t -p "$n" "$file" | sums | cut -d' ' -f1)"
		n=$((n + 1))
	done
	rm -f "$work/$sum"
	exit 0
fi

update=0
[ "$1" = "--update" ] && { update=1; shift; }
if [ $# -eq 0 ]; then
	if [ -n "$UNQUILL_GAMES" ]; then
		old=$IFS; IFS=:; set -- $UNQUILL_GAMES; IFS=$old
	else
		set -- games games-nonquill
	fi
fi

[ -x ./build/unquill_cli ] || make -s unquill_cli || exit 2
mkdir -p build/out
work=$(mktemp -d "${TMPDIR:-/tmp}/unquill-find.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT
export work here

# The game files, each sha256 once (the first path, in sorted order).
find "$@" -maxdepth 8 -type f 2>/dev/null |
	grep -iE '\.(sna|z80|tzx|tap|t64|d64|cdt|dsk|mgt|trd)$' | LC_ALL=C sort |
	while IFS= read -r f; do sums "$f"; done > "$work/sums"
[ -s "$work/sums" ] || { echo "no game files found" >&2; exit 2; }
awk '!seen[$1]++' "$work/sums" > "$work/unique"

jobs=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}
mkdir "$work/blocks"
while IFS= read -r line; do
	sum=${line%% *}
	file=${line#* }
	file=${file# }
	file=${file#\*}
	rel=$file
	for root in "$@"; do
		case "$file" in "$root"/*) rel=${file#"$root"/}; break ;; esac
	done
	printf '%s\0%s\0%s\0' "$sum" "$file" "$rel"
done < "$work/unique" |
	xargs -0 -n 3 -P "$jobs" sh -c \
		'sh "$here/findcheck.sh" --file "$1" "$2" "$3" > "$work/blocks/$1"' sh

# The blocks, by sha256.
out=build/out/findcheck.txt
(cd "$work/blocks" && LC_ALL=C ls | while IFS= read -r s; do cat "$s"; done) > "$out"

if [ "$update" = 1 ]; then
	cp "$out" findcheck.txt
	echo "findcheck.txt: $(grep -c '^[0-9a-f]' "$out") files"
	exit 0
fi
[ -f findcheck.txt ] || { echo "no findcheck.txt: make it with --update" >&2; exit 1; }

# Compare block by block, by sha256; the path line is not compared.
split() {
	awk -v dir="$2" '
		/^[0-9a-f]/ { f = dir "/" $1; print "" > f; close(f); next }
		{ print >> f; close(f) }' "$1"
}
mkdir "$work/want" "$work/got"
split findcheck.txt "$work/want"
split "$out" "$work/got"
pass=0 fail=0 missing=0 new=0
for f in "$work/want"/*; do
	s=$(basename "$f")
	if [ ! -f "$work/got/$s" ]; then
		missing=$((missing + 1))
	elif cmp -s "$f" "$work/got/$s"; then
		pass=$((pass + 1))
	else
		fail=$((fail + 1))
		echo "FAIL $(grep -m1 "^$s " findcheck.txt | cut -d' ' -f2-)"
		diff "$f" "$work/got/$s" | head -12
	fi
done
for f in "$work/got"/*; do
	s=$(basename "$f")
	[ -f "$work/want/$s" ] && continue
	new=$((new + 1))
	echo "NEW $(grep -m1 "^$s " "$out" | cut -d' ' -f2-)"
done
echo "$pass same, $fail changed, $new new, $missing missing"
[ "$fail" = 0 ] && [ "$new" = 0 ]
