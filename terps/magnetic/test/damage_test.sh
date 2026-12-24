#!/bin/sh
#
# damage_test.sh -- dumps the games of a few releases of manifest.tsv, and
# gives damaged copies of them to magtest: see damage_test.py. Releases that
# are not found are skipped, as in run_tests.sh.
#
#   damage_test.sh MAGTEST [folder ...]

cd "$(dirname "$0")" || exit 2
. ./fixtures.sh
magtest=$1
shift
if [ $# -eq 0 ]; then
	oldifs=$IFS
	IFS=:
	set -- $fixture_path
	IFS=$oldifs
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
tab=$(printf '\t')

# One with MaPi pictures, one with MaP2 pictures and hints, and one more
# of each kind in case those are missing.
for name in jinxter-1.05-dos fish-1.02-dos wonderland-1.21-dos collection-guild-dos; do
	IFS=$tab read -r _ file filesum _ <<ROW
$(grep "^$name$tab" manifest.tsv)
ROW
	if found=$(find_fixture "$file" "$filesum" "$@"); then
		mkdir "$tmp/$name"
		"./$magtest" --orig "$found" --dump "$tmp/$name" < /dev/null > /dev/null 2>&1
	else
		echo "SKIP $name ($file not found)"
	fi
done
set -- "$tmp"/*/
if [ ! -d "$1" ]; then
	echo "damage_test: no games found, nothing tested"
	exit 0
fi
python3 ./damage_test.py "$magtest" "$@"
