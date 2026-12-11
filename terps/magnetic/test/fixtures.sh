# fixtures.sh -- how run_tests.sh and appcheck.sh find the games, which
# are commercial and so not kept here. Sourced, by sh and by bash.

# The folders to search, colon-separated: $MAGNETIC_FIXTURES, or
# ~/Downloads.
fixture_path=${MAGNETIC_FIXTURES:-$HOME/Downloads}

sha() { shasum -a 256 "$@" | cut -d' ' -f1; }

# find_fixture FILE SHA256 FOLDER...: prints the path of a file named FILE
# (case ignored, up to five levels into the folders) with that sha256, the
# pinned file of a row of manifest.tsv. Fails if there is none.
find_fixture() {
	_ff_sum=$2
	# The name is a pattern to find: keep its brackets from being one.
	_ff_pattern=$(printf '%s' "$1" | sed 's/[][*?\\]/\\&/g')
	shift 2
	find "$@" -maxdepth 5 -iname "$_ff_pattern" -type f 2>/dev/null | {
		while IFS= read -r _ff_path; do
			if [ "$(sha "$_ff_path")" = "$_ff_sum" ]; then
				printf '%s\n' "$_ff_path"
				exit 0
			fi
		done
		exit 1
	}
}
