# Sourced by run_walkthroughs.sh and run_tools.sh, which set $here to this
# directory and have taken their options off the command line.

# find_corpus [games dir]: set $G to the games' folder, as an absolute path
# (the games run in folders of their own).  An absent corpus is a legitimate
# state, so then there is nothing to check.
find_corpus() {
    G=${1:-"$here/../games"}
    if [ ! -d "$G" ]; then
        echo "no corpus at $G -- run 'make gamesfetch' (see GAMES.md); skipping"
        exit 0
    fi
    case $G in /*) ;; *) G=$PWD/$G ;; esac
}

# make_work <name>: set $work to a new temporary folder, removed on exit.
make_work() {
    work=$(mktemp -d "${TMPDIR:-/tmp}/$1.XXXXXX") || exit 1
    trap 'rm -rf "$work"' EXIT INT TERM
}
