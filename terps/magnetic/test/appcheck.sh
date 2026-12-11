#!/bin/bash
#
# appcheck.sh -- check that commits leave the Glk front end's output alone.
#
#   appcheck.sh [commit ...]        (default: HEAD)
#
# For each commit, builds the Glk terp at the commit and at its parent,
# drives both through the same scripts with glkdrive (protodrive.py) and
# compares everything the terp sends to the app: text, windows, picture and
# map drawing, hyperlinks, mouse and timer requests. That is the app check
# for a refactor of Glk/, emu/ or loaders/. A commit that changes the
# output on purpose fails here, as it should.
#
# The scripts play Wonderland, from its original files so that the map and
# the items window are there, and The Guild of Thieves for DOS:
#   - the glk commands (graphics, gamma, animations, compass, items, map,
#     prompts, abbreviations, summary, version, commands, help, undo),
#     save and restore, and the hint menus;
#   - clicks: hotspots in the picture, names in the items window, the
#     compass, the map's six buttons and a sweep of its rooms;
#   - timer ticks, which draw the pictures and run the animations.
# The click coordinates assume glkdrive's 800x600 screen.
#
# Results, per commit and game:
#   SAME       the same messages in the same order
#   REORDERED  the same messages, some in another order
#   DIFF       the logs differ; see the files named (.norm is the .log
#              with the temp files named in order)
# A commit before 79f53282d checked against one after it gives REORDERED,
# because mouse input is now requested from the map before the picture.
#
# The games are found as run_tests.sh finds them (fixtures.sh), through
# manifest.tsv: folders given in $MAGNETIC_FIXTURES (colon-separated), or
# ~/Downloads, searched five levels deep.
#
# The terps link libglkimp.dylib from the Spatterlight Debug build
# (xcodebuild ... -configuration Debug build first), or from $GLKIMP_DIR.
# The work goes to $MAGNETIC_APPCHECK_DIR, default $TMPDIR/magnetic-appcheck.
# Each run has a home folder of its own there, for its autosaves: the
# app's are left alone.

cd "$(dirname "$0")" || exit 2
test_dir=$(pwd)
repo=$(git rev-parse --show-toplevel) || exit 2
work=${MAGNETIC_APPCHECK_DIR:-${TMPDIR:-/tmp}/magnetic-appcheck}
. ./fixtures.sh

# --- the libraries ----------------------------------------------------------

glkimp=$GLKIMP_DIR
if [ -z "$glkimp" ]; then
	glkimp=$(ls -dt "$HOME"/Library/Developer/Xcode/DerivedData/Spatterlight-*/Build/Products/Debug 2>/dev/null | head -1)
fi
if [ ! -f "$glkimp/libglkimp.dylib" ]; then
	echo "no libglkimp.dylib; build Spatterlight (Debug) or set GLKIMP_DIR" >&2
	exit 2
fi
rpaths=(-Wl,-rpath,@executable_path/../Frameworks)
# A Debug libglkimp may be built with the address sanitizer.
if otool -L "$glkimp/libglkimp.dylib" | grep -q asan; then
	rpaths+=(-Wl,-rpath,"$(clang -print-resource-dir)/lib/darwin")
fi

# --- the games --------------------------------------------------------------

IFS=: read -r -a folders <<< "$fixture_path"

# find_game ROW: the path of the manifest row's pinned file
find_game() {
	local file filesum
	file=$(awk -F'\t' -v row="$1" '$1 == row { print $2 }' manifest.tsv)
	filesum=$(awk -F'\t' -v row="$1" '$1 == row { print $3 }' manifest.tsv)
	find_fixture "$file" "$filesum" "${folders[@]}" && return 0
	echo "$1 ($file) not found" >&2
	return 1
}

mkdir -p "$work" || exit 2
for row in wonderland-1.21-dos guild-1.1-dos; do
	path=$(find_game "$row") || exit 2
	# A copy, so that nothing the terp writes lands beside the original.
	rm -rf "${work:?}/$row"
	cp -R "$(dirname "$path")" "$work/$row"
	eval "game_${row%%-*}=\"\$work/\$row/\$(basename \"\$path\")\""
done

# --- the scripts ------------------------------------------------------------

# Both start with a key for the title picture that builds from bbd6389d5 on
# show; earlier builds have none and drop the key, noting it in the log.
# The "look" after it keeps the next entries: glkdrive drops every key,
# tick and click entry at the head of the script when a line is wanted.
#
# Wonderland: picture peer 2 (800x474), hotspots "trees" at 20,20 and
# "river" at 570,370. With the items window opened first, the map is
# peer 4 (252x78); its buttons are along y 8, 13 pixels apart from x 10.
wonderland=(key:32 look tick:30 mouse:2:20:20 tick:5 mouse:2:570:370 tick:5 mouse:2:790:470
	"glk items on" click:Emily click:book "click:blue dress"
	click:E tick:30 click:W tick:30
	"glk map on" tick:10)
for x in 10 23 36 49 62 75 10 10; do
	wonderland+=(mouse:4:$x:8 tick:3)
done
for y in $(seq 20 14 76); do
	for x in $(seq 6 20 246); do
		wonderland+=(mouse:4:$x:$y tick:3)
	done
done
wonderland+=(look "glk map" tick:30 n tick:30 "glk compass" "glk items" "glk summary"
	"glk graphics off" look "glk graphics on" tick:30 look tick:30
	"glk gamma" "glk animations off" "glk prompts"
	w tick:30 s tick:30 e tick:30 "glk map off" "glk map on" tick:30 i
	"glk version" "glk commands off" "glk commands on" "glk help"
	save restore undo
	hint key:1 key:1 key:n key:n key:q key:q key:q look)

# Guild asks for no mouse input (it has no hotspots), so its two clicks
# are dropped; they check that.
guild=(key:32 look tick:30 mouse:2:100:100 mouse:2:300:200 n w
	"glk graphics" "glk gamma high" look
	"glk abbreviations off" l "glk abbreviations on" x
	"glk summary" "glk undo" s e "glk graphics off" n "glk graphics on" tick:30
	"glk gamma high" "glk gamma on" "glk gamma none" "glk gamma x" "glk g"
	"glk xyz" "glk" "glk help sc" "glk help a" "glk help qq" "glk script x"
	"glk inputlog" "glk readlog off" "glk version now"
	score hint key:q)

# --- building and running ---------------------------------------------------

# build COMMIT DIR: the Glk terp at COMMIT, as DIR/MacOS/magnetic. The
# folders, files and flags are spelled out here rather than taken from the
# commit, for one rule has to build every commit: the Makefile builds only
# magtest, and the folders were different before 79f53282d.
build() {
	local commit=$1 dir=$2 src d f sources=() includes=()
	rm -rf "$dir"
	mkdir -p "$dir/src" "$dir/MacOS" "$dir/Frameworks"
	# The Atari 8-bit loader takes its palette from common_sagadraw.
	git -C "$repo" archive "$commit" terps/magnetic terps/common_utils \
		terps/common_sagadraw | tar -x -C "$dir/src" || return 1
	src=$dir/src/terps/magnetic
	# The folders were Generic/ and Glk/ before 79f53282d.
	for d in Generic emu loaders Glk; do
		[ -d "$src/$d" ] || continue
		includes+=("-I$src/$d")
		for f in "$src/$d"/*.c; do
			case $(basename "$f") in
			gfxlink*.c | hintlink.c | main.c | myth.c | passwd.c | sndlink.c | xtract*.c)
				;; # the standalone tools of the original distribution
			*) sources+=("$f") ;;
			esac
		done
	done
	# The CPC loader reads its disks with common_utils' since fb68179d8.
	f=$dir/src/terps/common_utils/dsk_image.c
	[ -f "$f" ] && sources+=("$f")
	clang -O0 -g -w -DGARGLK -DSPATTERLIGHT -DMAGNETIC_GLKUNIX \
		"${includes[@]}" -I"$repo/glkimp" "${sources[@]}" "$repo/glkimp/main.c" \
		-L"$glkimp" -lglkimp "${rpaths[@]}" -o "$dir/MacOS/magnetic" || return 1
	cp "$glkimp/libglkimp.dylib" "$dir/Frameworks/"
	rm -rf "$dir/src"
}

# drive TERP GAME OUT SCRIPT...: OUT.log (the protocol), OUT.txt
# (glkdrive). OUT.home is the home folder: CFFIXED_USER_HOME puts
# Foundation's Application Support, and with it the autosaves, there.
drive() {
	local terp=$1 game=$2 out=$3
	shift 3
	rm -rf "$out.home"
	mkdir -p "$out.home"
	CFFIXED_USER_HOME=$out.home python3 -I "$test_dir/protodrive.py" \
		"$out.log" --timers "$terp" "$game" "$out.home" "$@" > "$out.txt" 2>&1
}

# normal LOG: LOG with the session's temp files (music, icons) named in
# the order they come, for mkstemps makes their names, and the resource
# numbers glkimp makes from them, different in every run.
normal() {
	python3 -I -c '
import sys
temp = "/NSIRD_magnetic_".encode().hex()
names = {}
lines = open(sys.argv[1]).read().split("\n")
for line in lines:
	f = line.split(" ")
	if len(f) > 6 and temp in f[6]:
		names.setdefault(f[1], "temp%d" % len(names))
for line in lines:
	f = line.split(" ")
	if len(f) > 6 and temp in f[6]:
		f[6] = "path"
	f = [names.get(x, x) if i == 1 else x for i, x in enumerate(f)]
	print(" ".join(f))
' "$1"
}

[ $# -gt 0 ] || set -- HEAD
status=0
for commit in "$@"; do
	name=$(git -C "$repo" rev-parse --short "$commit") || exit 2
	for side in old new; do
		rev=$commit; [ $side = old ] && rev=$commit^
		if ! build "$rev" "$work/$name-$side" > "$work/$name-$side.build" 2>&1; then
			echo "$name: the build of $rev failed; see $work/$name-$side.build"
			status=1
			continue 2
		fi
	done
	for game in wonderland guild; do
		eval "path=\$game_$game; script=(\"\${$game[@]}\")"
		for side in old new; do
			drive "$work/$name-$side/MacOS/magnetic" "$path" \
				"$work/$name-$game-$side" "${script[@]}"
		done
		old=$work/$name-$game-old new=$work/$name-$game-new
		normal "$old.log" > "$old.norm"
		normal "$new.log" > "$new.norm"
		if cmp -s "$old.norm" "$new.norm" && cmp -s "$old.txt" "$new.txt"; then
			result=SAME
		elif cmp -s "$old.txt" "$new.txt" &&
			cmp -s <(sort "$old.norm") <(sort "$new.norm"); then
			result=REORDERED
		else
			result="DIFF ($old.norm/.txt vs $new.norm/.txt)"
			status=1
		fi
		echo "$name $game $result: $(wc -l < "$new.log" | tr -d ' ') messages," \
			"$(grep -c -E 'mouse click|click link' "$new.txt") clicks"
		# The logs run to hundreds of megabytes; keep them only to look into.
		[ "$result" = SAME ] && rm -f "$old.log" "$new.log" "$old.norm" "$new.norm"
	done
done
exit $status
