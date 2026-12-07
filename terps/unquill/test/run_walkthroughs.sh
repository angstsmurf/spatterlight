#!/bin/sh
#
# run_walkthroughs.sh -- play the Quill corpus through walkthrough scripts.
#
# walkthroughs.tsv names a game file (its path under games/, which is not
# in git, and its sha256), a script in walkthroughs/, the text the game
# prints when it is won, and the state the script is known to reach:
#
#   win      the end text must appear in the transcript
#   partial  the script plays part of the game; the end text must not
#            appear (if it does, the row is reported as WON, so that it
#            can be promoted)
#
# Rows named BASE.1, BASE.2, ... are the parts of one game: they run in
# order in one folder, so the position part 1 saves is there for part 2
# to load.
#
# Each transcript is also pinned by its sha256, in walkthroughs.sums (name,
# tab, sha256), so that a change anywhere in a game's output shows, not
# only a lost ending. A row whose transcript differs is reported as DIFF,
# and one with no sum as NEW; both fail the run. The transcripts are too
# large for git (about 74 MB), so a row that matches keeps a copy in
# build/out/walk-pass/NAME.txt, and what differs from those copies is
# gathered in build/out/walk.diff. The copies are only on the machine that
# made them: without one, a DIFF row has nothing to be compared with.
#
#   run_walkthroughs.sh [--update] [name ...]
#                                       (all rows, or the rows named,
#                                        or whose BASE is named)
#
# --update pins the transcripts as they come out now, for the rows played
# whose state is as recorded. Read build/out/walk.diff before committing
# walkthroughs.sums.
#
# WALK_MANIFEST names another manifest in place of walkthroughs.tsv; its
# sums are in the file of the same name ending in .sums.
# JOBS games are played side by side (by default one per processor); the
# results are listed in the order of the manifest once all are done.
#
# A script has one input per line: a command, or an empty line for a key
# press. Lines that start with '#' are comments and are not sent. A line
# "#@ load kept position" makes the position the last part kept the one the
# game's load prompt reads, as a player picks it in the dialog when the
# parts come from two dumps in two folders, which the parts' own chaining
# does not link.
# Transcripts go to build/out/walk/NAME.txt.
#
# walkthroughs.tsv columns, tab-separated:
#   name, game (path under games/), sha256, script, end text, state, note
# A game path may end in "#N", to start at part N of a tape that holds
# several.

cd "$(dirname "$0")" || exit 2
here=$(pwd)
. ./lib.sh
games=${UNQUILL_GAMES:-$here/games}
games=${games%%:*}
manifest=${WALK_MANIFEST:-walkthroughs.tsv}
sumfile=${manifest%.tsv}.sums

# The work is split so that playing a row starts as few programs as can be:
# the main run hashes every game file in one go before play and every
# transcript in one go after it, and joins them to the manifest and the
# sums with awk. Hashing row by row in the groups (several programs a row)
# took three times as long as playing the games.

# --group FILE: play the rows of FILE, a game or the parts of one, in a
# folder of its own, and leave a result line for each in FILE.out and the
# names of the rows whose transcripts are to be checked against their sums
# in FILE.check. Each line of FILE is a manifest row after a column saying
# whether the game file is there with its sha256 (ok, missing, other).
if [ "$1" = --group ]; then
	group=$2
	work=$group.d
	mkdir -p "$work/run" || exit 2
	trap 'rm -rf "$work"' EXIT
	: > "$group.check"
	while IFS=$tab read -r found name file filesum script endtext state note; do
		partopt=
		case "$file" in
		*'#'[0-9]) partopt="-p ${file##*'#'}"; file=${file%'#'?} ;;
		esac
		case "$found" in
		missing) echo "SKIP $name ($file not found)"; continue ;;
		other) echo "SKIP $name ($file has another sha256)"; continue ;;
		esac
		path=$games/$file
		# The script's inputs, and whether it asks for the kept position
		# (exit status 3).
		awk '/^#@ load kept position$/ { k = 1 } !/^#/ { print }
			END { exit k ? 3 : 0 }' "walkthroughs/$script" > "$work/input"
		if [ $? = 3 ]; then
			kept=$(ls -t "$work/run"/unquill-part-* 2>/dev/null | head -n 1)
			[ -n "$kept" ] && cp "$kept" "$work/run/unquill-cli.sav"
		fi
		# With WALK_RAWLOG set to a folder, the game's text before it is
		# reflowed goes to NAME.raw there, for wrapcheck.py.
		if [ -n "$WALK_RAWLOG" ]; then
			export UNQUILL_RAWLOG="$WALK_RAWLOG/$name.raw"
		fi
		# With WALK_LAYOUTLOG set to a folder, each screen laid out goes to
		# NAME.layout there, for layoutcollect.py.
		if [ -n "$WALK_LAYOUTLOG" ]; then
			export UNQUILL_LAYOUTLOG="$WALK_LAYOUTLOG/$name.layout"
		fi
		# A game that runs away is stopped at 200 MB of output (the glyph
		# atlas in TMPDIR counts too, and grows past 80 MB) or 60 s. The
		# glyph atlas UnQuill writes to TMPDIR goes into $work, removed at
		# exit.
		(cd "$work/run" && export TMPDIR="$work" && ulimit -f 409600 && ulimit -t 60 && \
			exec "$here/build/unquill_cli" $partopt "$path" < "$work/input" \
			> "$here/build/out/walk/$name.txt" 2>/dev/null)
		if LC_ALL=C grep -qiF -- "$endtext" "build/out/walk/$name.txt"; then got=win; else got=partial; fi
		if [ "$got" = "$state" ]; then
			if [ "$got" = win ]; then echo "WIN  $name"
			else echo "PART $name"; fi
		elif [ "$got" = win ]; then
			echo "WON  $name (recorded as $state)"
		else
			echo "FAIL $name (no \"$endtext\" in build/out/walk/$name.txt)"
			continue
		fi
		echo "$name" >> "$group.check"
	done < "$group" > "$group.out"
	exit 0
fi

[ -x ./build/unquill_cli ] || make -s unquill_cli || exit 2
mkdir -p build/out/walk build/out/walk-pass
WALK_UPDATE=
if [ "$1" = --update ]; then WALK_UPDATE=1; shift; fi
export WALK_UPDATE
work=$(mktemp -d "${TMPDIR:-/tmp}/unquill-walk.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT
mkdir "$work/g"
# sha256sum where there is one (see lib.sh); both print "SUM  FILE".
if command -v sha256sum >/dev/null 2>&1; then shacmd=sha256sum; else shacmd="shasum -a 256"; fi
# shaall OUT: the sums of the files named, NUL-separated, on stdin, hashed
# JOBS batches at a time. Each batch writes a file of its own, since lines
# written to one by several at once can be cut into each other.
shaall() {
	rm -rf "$work/s" && mkdir "$work/s" &&
	xargs -0 -n 64 -P "$jobs" sh -c 'exec '"$shacmd"' "$@" > "$0/$$"' "$work/s" &&
	cat /dev/null "$work"/s/* > "$1"
}

wanted() {
	[ $# -eq 0 ] && return 0
	for w; do
		[ "$w" = "$name" ] || [ "$w" = "${name%.*}" ] && return 0
	done
	return 1
}

# The rows to play.
while IFS= read -r line; do
	case "$line" in '#'*|'') continue ;; esac
	name=${line%%"$tab"*}
	wanted "$@" || continue
	printf '%s\n' "$line"
done < "$manifest" > "$work/rows"

# The sha256 of each game file they name, all at once.
cut -f2 "$work/rows" | sed 's/#[0-9]$//' | sort -u | while IFS= read -r f; do
	[ -f "$games/$f" ] && printf '%s\0' "$f"
done > "$work/files"
if [ -s "$work/files" ]; then
	(cd "$games" && shaall "$work/gamesums" < "$work/files")
else
	: > "$work/gamesums"
fi

# A file of rows for each game, each row after whether its game file is
# there with the sha256 the manifest pins. The parts of a game, which follow
# each other in the manifest, share one.
awk -F"$tab" -v OFS="$tab" '
	FILENAME == ARGV[1] { sum = substr($0, 1, 64); have[substr($0, 67)] = sum; next }
	{
		f = $2; sub(/#[0-9]$/, "", f)
		found = !(f in have) ? "missing" : have[f] == $3 ? "ok" : "other"
		print found, $0
	}' "$work/gamesums" "$work/rows" > "$work/found"
rows=0 n=10000 base_prev= group=
while IFS= read -r line; do
	name=${line#*"$tab"}; name=${name%%"$tab"*}
	base=${name%.[0-9]}
	if [ "$base" = "$name" ] || [ "$base" != "$base_prev" ]; then
		n=$((n + 1)); group=$work/g/$n
	fi
	base_prev=$base
	printf '%s\n' "$line" >> "$group"
	rows=$((rows + 1))
done < "$work/found"

if [ "$rows" -gt 0 ]; then
	find "$work/g" -type f | sort | tr '\n' '\0' | WALK_MANIFEST=$manifest \
		xargs -0 -n 1 -P "$jobs" sh "$here/run_walkthroughs.sh" --group
fi
cat /dev/null "$work"/g/*.out > "$work/results" 2>/dev/null
cat /dev/null "$work"/g/*.check > "$work/checked" 2>/dev/null

# Each transcript against its pinned sum, and against the copy kept from
# the last run that matched: the sums of both, all at once.
: > build/out/walk.diff
: > "$work/newsums"
if [ -s "$work/checked" ]; then
	while IFS= read -r name; do
		printf 'walk/%s.txt\0' "$name"
		[ -f "build/out/walk-pass/$name.txt" ] && printf 'walk-pass/%s.txt\0' "$name"
	done < "$work/checked" > "$work/transcripts"
	cat "$sumfile" > "$work/oldsums" 2>/dev/null
	(cd build/out && shaall "$work/walksums" < "$work/transcripts")
	# One line a row: what to do with it, its name, and for DIFF what is
	# known of the kept copy (kept: it holds the pinned transcript).
	awk -F"$tab" -v update="$WALK_UPDATE" '
		FILENAME == ARGV[1] {
			sum = substr($0, 1, 64); f = substr($0, 67)
			if (f ~ /^walk-pass\//) { sub(/^walk-pass\//, "", f); sub(/\.txt$/, "", f); kept[f] = sum }
			else { sub(/^walk\//, "", f); sub(/\.txt$/, "", f); now[f] = sum }
			next
		}
		FILENAME == ARGV[2] { if (!/^#/ && NF) want[$1] = $2; next }
		{
			n = $0; s = now[n]; w = (n in want) ? want[n] : ""
			if (s == w) { if (kept[n] != s) print "copy", n; next }
			if (w != "" && kept[n] == w) print "diff", n
			if (update) { print "copy", n; print "sum", n, s; print (w != "" ? "UPDATED" : "PINNED"), n }
			else if (w != "") print "DIFF", n, (kept[n] == w ? "kept" : "")
			else print "NEW", n
		}' "$work/walksums" "$work/oldsums" "$work/checked" > "$work/verdicts"
	# The differences first, while the kept copies are the old ones.
	while read -r what name rest; do
		case "$what" in
		diff) { echo "=== $name"; diff "build/out/walk-pass/$name.txt" "build/out/walk/$name.txt"; } >> build/out/walk.diff ;;
		esac
	done < "$work/verdicts"
	while read -r what name rest; do
		case "$what" in
		copy) cp "build/out/walk/$name.txt" "build/out/walk-pass/$name.txt" ;;
		sum) printf '%s\t%s\n' "$name" "$rest" >> "$work/newsums" ;;
		UPDATED|PINNED) echo "$what $name" >> "$work/results" ;;
		DIFF)
			if [ "$rest" = kept ]; then
				with="diff build/out/walk-pass/$name.txt build/out/walk/$name.txt"
			else
				with="no copy of the pinned transcript in build/out/walk-pass"
			fi
			echo "DIFF $name ($with)" >> "$work/results" ;;
		NEW) echo "NEW  $name (no sum in $sumfile: pin it with --update)" >> "$work/results" ;;
		esac
	done < "$work/verdicts"
fi
# With --update the rows are counted, not listed.
grep -v '^UPDATED\|^PINNED' "$work/results"

# --update: the sums of the rows played replace or join those pinned, in
# the order of the manifest. Sums of rows no longer in it are dropped.
if [ -n "$WALK_UPDATE" ] && [ -s "$work/newsums" ]; then
	touch "$sumfile"
	awk -F"$tab" 'FILENAME == ARGV[1] { sum[$1] = $2; next }
		FILENAME == ARGV[2] { if (!($1 in sum)) sum[$1] = $2; next }
		/^#/ || !NF { next }
		$1 in sum { print $1 "\t" sum[$1] }' \
		"$work/newsums" "$sumfile" "$manifest" > "$work/sums" && cp "$work/sums" "$sumfile"
fi

count() { grep -c "^$1" "$work/results"; }
win=$(count 'W[IO]N') part=$(count PART) bad=$(count FAIL) skip=$(count SKIP)
differ=$(count DIFF) new=$(count NEW) updated=$(count UPDATED) pinned=$(count PINNED)
lost=$((rows - win - part - bad - skip))
[ "$lost" = 0 ] || echo "FAIL $lost rows gave no result"
changed=$(grep -c '^===' build/out/walk.diff)
if [ "$changed" -gt 0 ]; then
	echo "$changed transcripts compared with their kept copies:" \
		"$(grep -c '^>' build/out/walk.diff) lines added," \
		"$(grep -c '^<' build/out/walk.diff) removed (build/out/walk.diff)"
fi
[ "$((updated + pinned))" = 0 ] || echo "$updated transcripts pinned anew, $pinned for the first time ($sumfile)"
[ "$((differ + new))" = 0 ] || echo "$differ transcripts differ from their sums, $new have none"
echo "$win won, $part partial, $((bad + lost)) failed, $skip skipped"
[ "$((bad + lost + differ + new))" = 0 ]
