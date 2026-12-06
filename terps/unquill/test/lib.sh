# lib.sh -- what the test scripts beside it share. Sourced by
# run_tests.sh, run_pictures.sh, run_walkthroughs.sh and findcheck.sh once
# they have gone to this folder and set `here` to it.
#
# Sets tab and jobs (JOBS, or one per processor), and defines:
#
#   sums FILE ...           sha256sum's output for the files
#   sha FILE ...            the sha256 alone
#   list_game_files [folder ...]
#                           every file five levels under the folders (or
#                           $UNQUILL_GAMES, colon-separated, or games/),
#                           as absolute paths, into $work/files
#   find_game NAME SHA256   the path in $work/files of the file of that name
#                           (in any case) and sha256, if there is one
#   collect_games MANIFEST  copy each game a manifest pins (name, tab, file
#                           name, tab, sha256, ...) from $work/files into
#                           games/, under the manifest's file name
#
# The scripts that use $work make it themselves.

tab=$(printf '\t')
jobs=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}

# sha256sum starts far faster than shasum, which is a Perl script.
if command -v sha256sum >/dev/null 2>&1; then
	sums() { sha256sum "$@"; }
else
	sums() { shasum -a 256 "$@"; }
fi
sha() { sums "$@" | cut -d' ' -f1; }

# Absolute paths, as the games are played in folders of their own.
list_game_files() {
	if [ $# -eq 0 ]; then
		if [ -n "$UNQUILL_GAMES" ]; then
			_old=$IFS; IFS=:; set -- $UNQUILL_GAMES; IFS=$_old
		else
			set -- "$here/games"
		fi
	fi
	for _d; do
		case "$_d" in /*) ;; *) _d=$here/$_d ;; esac
		find "$_d" -maxdepth 5 -type f 2>/dev/null
	done > "$work/files"
}

find_game() {
	awk -F/ -v want="$1" 'tolower($NF) == tolower(want)' \
		"$work/files" > "$work/candidates"
	while IFS= read -r _path; do
		if [ "$(sha "$_path")" = "$2" ]; then
			echo "$_path"
			return
		fi
	done < "$work/candidates"
}

collect_games() {
	mkdir -p games
	grep -v '^#' "$1" | while IFS=$tab read -r _name _file _sum _rest; do
		[ -n "$_name" ] || continue
		if [ -f "games/$_file" ] && [ "$(sha "games/$_file")" = "$_sum" ]; then
			continue
		fi
		_path=$(find_game "$_file" "$_sum")
		if [ -n "$_path" ]; then
			cp "$_path" "games/$_file" && echo "COPIED $_name ($_file)"
		else
			echo "MISSING $_name ($_file)"
		fi
	done
}
