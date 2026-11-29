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
# with the manifest, and checks that the game opens with a picture. Releases that are not found are skipped.
#
#   run_tests.sh [--update] [folder ...]
#
# Folders are searched five levels deep. Without any, $MAGNETIC_FIXTURES
# (colon-separated) is used, or ~/Downloads. --update rewrites the hashes
# in the manifest from what the loaders give now.
#
# manifest.tsv columns, tab-separated:
#   name, pinned file name, its sha256, .mag sha256, gfxcheck sha256,
#   walkthrough script (or -), transcript sha256

cd "$(dirname "$0")" || exit 2
manifest=manifest.tsv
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

cc -O2 -w -I../Generic -o mt magtest.c ../Generic/emu.c ../Generic/m68k.c ../Generic/amiga_disk.c ../Generic/amiga_music.c ../Generic/st_disk.c ../Generic/mac_disk.c ../Generic/loaders.c \
	../Generic/loader_mw.c ../Generic/loader_amiga.c ../Generic/loader_msdos.c ../Generic/loader_c64.c ../Generic/loader_cpc.c ../Generic/loader_atari8.c ../Generic/loader_apple2.c ../Generic/loader_archimedes.c || exit 2

sha() { shasum -a 256 "$@" | cut -d' ' -f1; }

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
pass=0 fail=0 skip=0
tab=$(printf '\t')

: > "$tmp/manifest"
while IFS=$tab read -r name file filesum magsum gfxsum script playsum; do
	case $name in
	''|'#'*)
		printf '%s\n' "$name${file:+$tab$file}" >> "$tmp/manifest"
		continue ;;
	esac
	found=
	# The name is a pattern to find: keep its brackets from being one.
	pattern=$(printf '%s' "$file" | sed 's/[][*?\\]/\\&/g')
	find "$@" -maxdepth 5 -iname "$pattern" -type f 2>/dev/null > "$tmp/candidates"
	while IFS= read -r path; do
		if [ "$(sha "$path")" = "$filesum" ]; then
			found=$path
			break
		fi
	done < "$tmp/candidates"
	if [ -z "$found" ]; then
		echo "SKIP $name ($file not found)"
		skip=$((skip + 1))
		printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$file" "$filesum" "$magsum" "$gfxsum" "$script" "$playsum" >> "$tmp/manifest"
		continue
	fi
	rm -rf "$tmp/out"
	mkdir "$tmp/out"
	# A release without pictures fails the picture check; that it has none
	# is part of what the manifest's checksum of the output records.
	if ! ./mt --orig "$found" --dump "$tmp/out" --gfxcheck > "$tmp/gfxcheck" 2>&1 &&
		[ "$(tail -1 "$tmp/gfxcheck")" != "gfxcheck: no graphics loaded" ]; then
		echo "FAIL $name: magtest failed: $(tail -1 "$tmp/gfxcheck")"
		fail=$((fail + 1))
		printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$file" "$filesum" "$magsum" "$gfxsum" "$script" "$playsum" >> "$tmp/manifest"
		continue
	fi
	newmag=$(sha "$tmp/out/game.mag")
	newgfx=$(sha "$tmp/gfxcheck")
	summary=$(tail -1 "$tmp/gfxcheck")
	newplay=-
	if [ -n "$script" ] && [ "$script" != - ]; then
		newplay=$({ ./mt --gfx-off --exits --items --orig "$found" < "../Scripts/$script"
			./mt --hotspots --orig "$found"; } 2> /dev/null | sha)
		summary="$summary; $script played"
	fi
	if [ $update = 1 ]; then
		echo "SET  $name: $summary"
		magsum=$newmag
		gfxsum=$newgfx
		playsum=$newplay
	elif [ "$newmag" != "$magsum" ]; then
		echo "FAIL $name: .mag differs"
		fail=$((fail + 1))
	elif [ "$newgfx" != "$gfxsum" ]; then
		echo "FAIL $name: pictures differ ($summary)"
		fail=$((fail + 1))
	elif [ "$newplay" != "${playsum:--}" ]; then
		echo "FAIL $name: transcript of $script differs"
		fail=$((fail + 1))
	elif [ "$summary" = "${summary#gfxcheck: no graphics}" ] &&
		! ./mt --orig "$found" < /dev/null 2> /dev/null | grep -q '^.*\[pic '; then
		# Every release with pictures shows one with its first room. The
		# Magnetic Windows ones only do so because emu.c sets their
		# graphics flag.
		echo "FAIL $name: no picture at the start of the game"
		fail=$((fail + 1))
	else
		echo "PASS $name: $summary"
		pass=$((pass + 1))
	fi
	printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$file" "$filesum" "$magsum" "$gfxsum" "$script" "$playsum" >> "$tmp/manifest"
done < "$manifest"

if [ $update = 1 ]; then
	cp "$tmp/manifest" "$manifest"
	echo "manifest updated"
	exit 0
fi
echo "$pass passed, $fail failed, $skip skipped"
[ $fail -eq 0 ]
