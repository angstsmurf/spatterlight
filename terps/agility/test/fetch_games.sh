#!/bin/sh
#
# fetch_games.sh -- populate and verify the (untracked) AGT game corpus.
#
# The AGT games the walkthrough suite replays are third-party and are never
# committed; only their checksums are, in games.manifest.tsv.  This script reads
# that manifest and either checks what is on disk against it (verify, the
# default) or downloads the rows that have a recorded online source (fetch).
#
#   sh test/fetch_games.sh            # verify games/
#   sh test/fetch_games.sh fetch      # download what is missing
#   sh test/fetch_games.sh manual     # list rows that need a manual download
#
# Each manifest row is one file of one game -- an AGT game is a family of
# files sharing a stem (GAME.D$$, GAME.DA1-.DA6, .TTL, .INS, .VOC, .OPT, .CFG,
# .HNT, or a single GAME.AGX) -- installed into games/<archive>/.  The member
# column names the file inside the archive.  "OUTER|inner" means the archive
# holds a self-extracting DOS executable (OUTER) that has to be unpacked in
# turn; "st:PATH" means the archive is an Atari ST floppy image (.msa or .st,
# or a zip holding one, as AtariMania ships them) and PATH the file on the
# disk, read by harness/stdisk.py; "-" means the source URL is the file
# itself.
#
# fetch never installs a file whose sha256 does not match the manifest, and
# verify fails on a mismatch (but not on a missing file -- an absent corpus is a
# legitimate state that makes the walkthrough harness skip).  See test/GAMES.md.
#
# Extraction uses unzip where it can and falls back to unar (The Unarchiver's
# command-line tool) for what unzip cannot open: firstadv.zip is Imploded,
# easter.arc is an ARC archive, and two games ship as ZIP/LHa SFX executables.
#
# Env:
#   AGT_GAMES_DIR     corpus location (default test/games)
#   AGT_GAMES_CACHE   archive cache   (default test/.game-cache)

set -u

here=$(cd "$(dirname "$0")" && pwd)
dir=${AGT_GAMES_DIR:-$here/games}
cache=${AGT_GAMES_CACHE:-$here/.game-cache}
manifest=$here/games.manifest.tsv

if command -v shasum >/dev/null 2>&1; then
  sha256() { shasum -a 256 "$1" | awk '{print $1}'; }
elif command -v sha256sum >/dev/null 2>&1; then
  sha256() { sha256sum "$1" | awk '{print $1}'; }
else
  echo "fetch_games.sh: need shasum or sha256sum" >&2
  exit 2
fi

short() { echo "$1" | cut -c1-8; }

# Archives are cached under their file name.  Internet Archive items reuse
# names (two items hold a HUGECAVE.zip, and CAVE.zip would clash with the
# Archive's cave.zip on a case-insensitive disk), so those get the item id in
# front: https://archive.org/download/ID/FILE -> ID__FILE.
cache_path() {
  _base=$(basename "$1" | sed 's/%20/ /g')
  case "$1" in
    https://archive.org/download/*)
      _id=${1#https://archive.org/download/}; _id=${_id%%/*}
      _base="${_id}__$_base" ;;
  esac
  echo "$cache/$_base"
}

download() {                            # download URL -> cache, echo the path
  _dst=$(cache_path "$1")
  [ -s "$_dst" ] && { echo "$_dst"; return 0; }
  mkdir -p "$cache" || return 1
  # -L is not optional for ifarchive.org: it 302s every file URL to
  # ukrestrict.ifarchive.org, and without it curl saves the redirect stub.
  # The Internet Archive is asked for one file at a time, with a pause after
  # each, rather than in a burst.
  case "$1" in https://archive.org/*|https://web.archive.org/*) sleep 3 ;; esac
  # -g: AtariMania's file names have brackets, which curl would glob.
  if curl -gfsSL --retry 2 --max-time 900 -o "$_dst.part" "$1" < /dev/null; then
    mv "$_dst.part" "$_dst"; echo "$_dst"; return 0
  fi
  rm -f "$_dst.part"
  return 1
}

# unpack ARCHIVE -> echo a directory holding its full contents (cached).
unpack() {
  _out="$1.d"
  if [ ! -d "$_out" ]; then
    command -v unar >/dev/null 2>&1 || { echo "fetch_games.sh: need unar to unpack $(basename "$1")" >&2; return 1; }
    rm -rf "$_out.part"
    unar -q -f -o "$_out.part" "$1" >/dev/null 2>&1 < /dev/null || { rm -rf "$_out.part"; return 1; }
    mv "$_out.part" "$_out"
  fi
  echo "$_out"
}

# locate DIR MEMBER -> echo the unpacked file whose path ends in MEMBER.  unar
# wraps the output in a folder named after the archive only when the archive
# has more than one top-level entry, so match on the tail of the path.
# MEMBER is matched literally: TOSEC names such as "...(SW)[AGT].adf" carry
# brackets, which find would read as a character class.
locate() {
  _pat=$(printf '%s' "$2" | sed 's/[][*?]/\\&/g')
  _hit=$(find "$1" -type f -path "*/$_pat" 2>/dev/null | head -n 1)
  [ -n "$_hit" ] || _hit=$(find "$1" -type f -name "$(basename "$_pat")" 2>/dev/null | head -n 1)
  [ -n "$_hit" ] && echo "$_hit"
}

extract() {                             # extract ARCHIVE MEMBER -> DEST
  case "$2" in
    st:*)
      python3 -I "$here/harness/stdisk.py" extract "$1" "${2#st:}" "$3" \
        < /dev/null && return 0          # may be empty: RAPTURE.DA3 is
      ;;
    *'|'*)
      _outer=${2%%|*}; _inner=${2#*|}
      _d=$(unpack "$1") || return 1
      _o=$(locate "$_d" "$_outer") || return 1
      _d2=$(unpack "$_o") || return 1
      _f=$(locate "$_d2" "$_inner") && cp "$_f" "$3" && return 0
      ;;
    *)
      if unzip -p "$1" "$2" > "$3" 2>/dev/null < /dev/null && [ -s "$3" ]; then
        return 0
      fi
      _d=$(unpack "$1") || { rm -f "$3"; return 1; }
      _f=$(locate "$_d" "$2") && cp "$_f" "$3" && return 0
      ;;
  esac
  rm -f "$3"
  return 1
}

mode=verify
for arg in "$@"; do
  case "$arg" in
    verify|fetch|manual) mode=$arg ;;
    -h|--help) sed -n '2,32p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "fetch_games.sh: unknown argument '$arg'" >&2; exit 2 ;;
  esac
done

[ "$mode" = fetch ] && mkdir -p "$dir"
tab=$(printf '\t')
n_ok=0 n_missing=0 n_bad=0 n_manual=0 n_got=0 n_fail=0

while IFS="$tab" read -r file size sha source member title note; do
  case "$file" in ''|'#'*) continue ;; esac
  path="$dir/$file"

  if [ "$mode" = manual ]; then
    [ "$source" = "-" ] && { n_manual=$((n_manual + 1)); printf 'MANUAL   %-36s %s\n' "$file" "$note"; }
    continue
  fi

  if [ -f "$path" ]; then
    got=$(sha256 "$path")
    if [ "$got" = "$sha" ]; then n_ok=$((n_ok + 1)); continue; fi
    n_bad=$((n_bad + 1))
    printf 'MISMATCH %-36s have %s.. want %s..\n' "$file" "$(short "$got")" "$(short "$sha")"
    continue
  fi

  if [ "$source" = "-" ]; then
    n_manual=$((n_manual + 1))
    [ "$mode" = fetch ] && printf 'MANUAL   %-36s %s\n' "$file" "$note"
    continue
  fi
  if [ "$mode" != fetch ]; then n_missing=$((n_missing + 1)); continue; fi

  if ! archive=$(download "$source"); then
    n_fail=$((n_fail + 1)); printf 'FAILED   %-36s download failed: %s\n' "$file" "$source"; continue
  fi
  mkdir -p "$(dirname "$path")" || { n_fail=$((n_fail + 1)); continue; }
  tmp="$path.fetching"
  if [ "$member" = "-" ]; then
    cp "$archive" "$tmp" || { n_fail=$((n_fail + 1)); continue; }
  elif ! extract "$archive" "$member" "$tmp"; then
    n_fail=$((n_fail + 1))
    printf 'FAILED   %-36s cannot extract %s from %s\n' "$file" "$member" "$(basename "$archive")"
    continue
  fi
  got=$(sha256 "$tmp")
  if [ "$got" = "$sha" ]; then
    mv "$tmp" "$path"; n_got=$((n_got + 1))
  else
    rm -f "$tmp"; n_fail=$((n_fail + 1))
    printf 'FAILED   %-36s upstream no longer matches (got %s..) %s\n' "$file" "$(short "$got")" "$source"
  fi
done < "$manifest"

if [ "$mode" = manual ]; then
  printf 'agt: %d row(s) to download by hand\n' "$n_manual"; exit 0
fi
printf 'agt: %d ok' "$n_ok"
[ "$n_got"     -gt 0 ] && printf ', %d fetched'    "$n_got"
[ "$n_missing" -gt 0 ] && printf ', %d missing'    "$n_missing"
[ "$n_manual"  -gt 0 ] && printf ', %d manual'     "$n_manual"
[ "$n_bad"     -gt 0 ] && printf ', %d MISMATCHED' "$n_bad"
[ "$n_fail"    -gt 0 ] && printf ', %d failed'     "$n_fail"
printf ' (%s)\n' "$dir"
[ "$n_bad" -gt 0 ] || [ "$n_fail" -gt 0 ] && exit 1
exit 0
