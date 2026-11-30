#!/bin/sh
#
# run_tests.sh -- loader tests for the Magnetic Scrolls terp.
#
# The games are commercial, so no fixtures are kept here. manifest.tsv pins
# one file of each known release by sha256; this script looks for those
# files and, for each release it finds, loads the game from them with
# magtest and compares
#
#   - the sha256 of the .mag the loader builds, and
#   - the sha256 of the --gfxcheck report (every picture decoded, every
#     animation run to its end)
#
#   - the sha256 of the transcript of a walkthrough from ../Scripts, played
#     with the seed the script names (text, "[pic NAME]" lines and, for
#     the Magnetic Windows games, the "[exits ...]" lines of the exits
#     the game reports for the compass and the "[carried: ...]",
#     "[worn: ...]" and "[room: ...]" item lists), followed by the --hotspots
#     report of what a grid of points hits in each picture
#
#   - for some releases, the sha256 of the transcript of a short script
#     from undo/ that takes back turns (twice in a row, and a move to
#     another room), saves, restarts and restores
#
# with the manifest, and checks that the game opens with a picture. Releases that are not found are skipped.
#
#   run_tests.sh [--update] [folder ...]
#
# The releases are checked in parallel, $MAGNETIC_JOBS at a time (default:
# the number of CPUs); the report keeps the manifest's order. magtest is
# built with the Makefile beside this script.
#
# Folders are searched five levels deep. Without any, $MAGNETIC_FIXTURES
# (colon-separated) is used, or ~/Downloads. --update rewrites the hashes
# in the manifest from what the loaders give now.
#
# manifest.tsv columns, tab-separated:
#   name, pinned file name, its sha256, .mag sha256, gfxcheck sha256,
#   walkthrough script (or -), transcript sha256, and optionally a script
#   from undo/ and the sha256 of its transcript

cd "$(dirname "$0")" || exit 2
manifest=manifest.tsv
tab=$(printf '\t')
sha() { shasum -a 256 "$@" | cut -d' ' -f1; }

# One release: run_tests.sh --row update work line-file folder ...
# Writes the report line to line-file.out, the manifest line to
# line-file.man and PASS/FAIL/SKIP to line-file.status.
if [ "$1" = "--row" ]; then
	update=$2 work=$3 row=$4
	shift 4
	IFS=$tab read -r name file filesum magsum gfxsum script playsum undo undosum < "$row"
	out=$row.dir
	report() { echo "$2" > "$row.out"; echo "$1" > "$row.status"; }
	finish() {
		printf '%s\t%s\t%s\t%s\t%s\t%s\t%s' "$name" "$file" "$filesum" "$magsum" "$gfxsum" "$script" "$playsum" > "$row.man"
		[ -n "$undo" ] && printf '\t%s\t%s' "$undo" "$undosum" >> "$row.man"
		echo >> "$row.man"
		rm -rf "$out"
		exit 0
	}
	found=
	# The name is a pattern to find: keep its brackets from being one.
	pattern=$(printf '%s' "$file" | sed 's/[][*?\\]/\\&/g')
	find "$@" -maxdepth 5 -iname "$pattern" -type f 2>/dev/null > "$row.candidates"
	while IFS= read -r path; do
		if [ "$(sha "$path")" = "$filesum" ]; then
			found=$path
			break
		fi
	done < "$row.candidates"
	if [ -z "$found" ]; then
		report SKIP "SKIP $name ($file not found)"
		finish
	fi
	mkdir "$out"
	# A release without pictures fails the picture check; that it has none
	# is part of what the manifest's checksum of the output records.
	if ! ./mt --orig "$found" --dump "$out" --gfxcheck > "$row.gfxcheck" 2>&1 &&
		[ "$(tail -1 "$row.gfxcheck")" != "gfxcheck: no graphics loaded" ]; then
		report FAIL "FAIL $name: magtest failed: $(tail -1 "$row.gfxcheck")"
		finish
	fi
	newmag=$(sha "$out/game.mag")
	newgfx=$(sha "$row.gfxcheck")
	summary=$(tail -1 "$row.gfxcheck")
	newplay=-
	if [ -n "$script" ] && [ "$script" != - ]; then
		newplay=$({ ./mt --gfx-off --exits --items --orig "$found" < "../Scripts/$script"
			./mt --hotspots --orig "$found"; } 2> /dev/null | sha)
		summary="$summary; $script played"
	fi
	newundo=
	if [ -n "$undo" ]; then
		newundo=$(./mt --gfx-off --exits --items --orig "$found" < "undo/$undo" 2> /dev/null | sha)
		summary="$summary; undo/$undo played"
	fi
	if [ "$update" = 1 ]; then
		report SET "SET  $name: $summary"
		magsum=$newmag
		gfxsum=$newgfx
		playsum=$newplay
		undosum=$newundo
	elif [ "$newmag" != "$magsum" ]; then
		report FAIL "FAIL $name: .mag differs"
	elif [ "$newgfx" != "$gfxsum" ]; then
		report FAIL "FAIL $name: pictures differ ($summary)"
	elif [ "$newplay" != "${playsum:--}" ]; then
		report FAIL "FAIL $name: transcript of $script differs"
	elif [ "$newundo" != "$undosum" ]; then
		report FAIL "FAIL $name: transcript of undo/$undo differs"
	elif [ "$summary" = "${summary#gfxcheck: no graphics}" ] &&
		! ./mt --orig "$found" < /dev/null 2> /dev/null | grep -q '^.*\[pic '; then
		# Every release with pictures shows one with its first room. The
		# Magnetic Windows ones only do so because emu.c sets their
		# graphics flag.
		report FAIL "FAIL $name: no picture at the start of the game"
	else
		report PASS "PASS $name: $summary"
	fi
	finish
fi

update=0
if [ "$1" = "--update" ]; then
	update=1
	shift
fi
if [ $# -eq 0 ]; then
	oldifs=$IFS
	IFS=:
	set -- ${MAGNETIC_FIXTURES:-$HOME/Downloads}
	IFS=$oldifs
fi

make -s mt || exit 2

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# One file per line of the manifest; comments are kept as they are.
n=0
while IFS= read -r line; do
	n=$((n + 1))
	row=$tmp/$(printf '%04d' $n)
	case $line in
	''|'#'*)
		printf '%s\n' "$line" > "$row.man" ;;
	*)
		printf '%s\n' "$line" > "$row"
		echo "$row" >> "$tmp/rows" ;;
	esac
done < "$manifest"

jobs=${MAGNETIC_JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)}
[ -s "$tmp/rows" ] && xargs -P "$jobs" -I{} sh "./$(basename "$0")" --row "$update" "$tmp" {} "$@" < "$tmp/rows"

pass=0 fail=0 skip=0
: > "$tmp/manifest"
for man in "$tmp"/*.man; do
	cat "$man" >> "$tmp/manifest"
	row=${man%.man}
	[ -f "$row.out" ] || continue
	cat "$row.out"
	case $(cat "$row.status") in
	PASS) pass=$((pass + 1)) ;;
	FAIL) fail=$((fail + 1)) ;;
	SKIP) skip=$((skip + 1)) ;;
	esac
done

if [ $update = 1 ]; then
	cp "$tmp/manifest" "$manifest"
	echo "manifest updated"
	exit 0
fi
echo "$pass passed, $fail failed, $skip skipped"
[ $fail -eq 0 ]
