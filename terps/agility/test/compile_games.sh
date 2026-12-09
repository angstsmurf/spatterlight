#!/bin/sh
#
# compile_games.sh -- build the corpus games that exist only as AGT source.
#
# The IF Archive's games/source/agt/ holds sources for games that were never
# distributed compiled.  This script downloads each source archive and the DOS
# AGT compiler, runs the compiler under DOSBox-X, and installs the game files
# (GAME.D$$, GAME.DA1-.DA5) into games/<folder>/.  The compiler's output is the
# same on every run, so games.manifest.tsv pins these files by sha256 like any
# other (their rows have source "-"); the .TTL and .INS files come straight
# from the source archive and are ordinary fetch rows.
#
# Six more games are the sample sources of the AGT Master's Edition
# (programming/agt/agtmastr.zip): Adventureland, Pirate Adventure, Brainscape,
# and the kit's own later builds of Hurry!, PORK I and Squynchia.  They are single
# .AGT files for its MCOMPILE.EXE, which also writes the .TTL, .INS and .VOC
# from the source, so for these every installed file is compiled.
#
#   sh test/compile_games.sh          # build what is missing
#   sh test/compile_games.sh cave     # just the folders named
#   sh test/fetch_games.sh fetch      # then: the .TTL/.INS files, and verify
#
# Needs DOSBox-X (DOSBOX_X_BIN, default "dosbox-x" on the PATH), curl and
# unzip.  DOSBox-X runs without a window and is killed once the compiler
# returns; it is never asked to quit.
#
# Env:
#   DOSBOX_X_BIN      the DOSBox-X binary
#   AGT_GAMES_DIR     corpus location (default test/games)
#   AGT_GAMES_CACHE   archive cache   (default test/.game-cache)

set -u

here=$(cd "$(dirname "$0")" && pwd)
dir=${AGT_GAMES_DIR:-$here/games}
cache=${AGT_GAMES_CACHE:-$here/.game-cache}
dosbox=${DOSBOX_X_BIN:-dosbox-x}
src=https://ifarchive.org/if-archive/games/source/agt
tools=https://ifarchive.org/if-archive/programming/agt

# folder  source archive  game stem  compiler
#   std: COMPILE.EXE from agt135.zip (AGT 1.35)
#   big: COMPILEB.EXE from agtbig.zip (the BIG version, 1.7), for sources
#        numbered for it (nouns from 300, creatures from 500)
#   master: MCOMPILE.EXE of the Master's Edition 1.56; the "archive" is the
#        zip inside agtmastr.zip that holds GAME.AGT
games='
andkara   andkara.zip   ANDKARA   std
bigdate   bigd-src.zip  BIGDATE   std
cave      cave.zip      CAVE      std
detectiv  detectiv.zip  DETECTIV  std
fastlane  fastlane.zip  FASTLANE  std
house     house.zip     HOUSE     std
lady      lady.zip      LADY      std
mansion   mansion.zip   MANSION   std
mold      mold.zip      MOLD      std
muna      muna.zip      MUNA      std
murder    murder.zip    MURDER    std
paranoia  paranoia.zip  PARANOIA  std
pyramid   pyramid.zip   PYRAMID   std
rapture   rapture.zip   RAPTURE   std
stcadv    stcadv.zip    STCADV    big
twoways   twoways.zip   TWOWAYS   std
undergnd  undergnd.zip  UNDERGND  std
water     water.zip     WATER     std
wpc       wpc.zip       WPC       std
zimlab    zimlab.zip    ZIMLAB    std
advland   ADVLAND.ZIP   ADVLAND   master
pirate    PIRATE.ZIP    PIRATE    master
brain     BRAIN.ZIP     BRAIN     master
hurry_me  HURRY.ZIP     HURRY     master
pork_me   PORK.ZIP      PORK      master
squyn_me  SQUYNCH.ZIP   SQUYNCH   master
'

download() {                            # download URL -> cache, echo the path
  _dst="$cache/$(basename "$1")"
  [ -s "$_dst" ] && { echo "$_dst"; return 0; }
  mkdir -p "$cache" || return 1
  if curl -fsSL --retry 2 --max-time 900 -o "$_dst.part" "$1" < /dev/null; then
    mv "$_dst.part" "$_dst"; echo "$_dst"; return 0
  fi
  rm -f "$_dst.part"
  return 1
}

# compile WORKDIR COMPILER STEM: the compiler stops twice for RETURN, which
# AUTOTYPE supplies; DONE.TXT appears when it has returned to the prompt.
compile() {
  rm -f "$1/DONE.TXT"
  SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "$dosbox" -fastlaunch -nopromptfolder \
    -set "cpu cycles=max" -set "dosbox quit warning=false" \
    -c "mount c $1" -c "c:" \
    -c "autotype -w 2 -p 1.5 enter enter enter enter enter enter enter enter enter enter" \
    -c "$2 $3" -c "echo done > DONE.TXT" > "$1/dosbox.log" 2>&1 < /dev/null &
  _pid=$!
  _i=0
  while [ $_i -lt 240 ] && [ ! -f "$1/DONE.TXT" ] && kill -0 $_pid 2>/dev/null; do
    sleep 0.5; _i=$((_i + 1))
  done
  sleep 0.5
  kill -9 $_pid 2>/dev/null; wait $_pid 2>/dev/null
  [ -f "$1/DONE.TXT" ]
}

command -v "$dosbox" >/dev/null 2>&1 || { echo "compile_games.sh: need DOSBox-X (set DOSBOX_X_BIN)" >&2; exit 2; }

work=$(mktemp -d "${TMPDIR:-/tmp}/agtcompile.XXXXXX") || exit 2
trap 'rm -rf "$work"' EXIT

echo "$games" | while read -r folder zip stem kind; do
  [ -n "$folder" ] || continue
  if [ $# -gt 0 ]; then
    case " $* " in *" $folder "*) ;; *) continue ;; esac
  fi
  if [ -f "$dir/$folder/$stem.D\$\$" ]; then
    printf 'have     %s\n' "$folder"; continue
  fi
  w="$work/$folder"; mkdir -p "$w/in" || exit 2
  if [ "$kind" = master ]; then
    # MCOMPILE reads GAME.AGT and, from the current directory, STDDEFS.AGT
    # (#INCLUDEd), AGT.STD (the default messages, compiled into GAME.DA6)
    # and AGT.VOC; all but the source are in the kit's MASTERS.ZIP.
    if ! m=$(download "$tools/agtmastr.zip"); then
      printf 'FAILED   %s: download failed\n' "$folder"; continue
    fi
    unzip -p "$m" MASTERS.ZIP > "$w/in/masters.zip" < /dev/null
    unzip -p "$m" "$zip" > "$w/in/game.zip" < /dev/null
    unzip -qqo "$w/in/masters.zip" MCOMPILE.EXE AGT.STD STDDEFS.AGT AGT.VOC -d "$w" < /dev/null
    unzip -qqo "$w/in/game.zip" "$stem.AGT" -d "$w" < /dev/null
    rm -rf "$w/in"
    if ! compile "$w" MCOMPILE "$stem" || [ ! -s "$w/$stem.DA1" ]; then
      printf 'FAILED   %s: the compiler did not finish\n' "$folder"; continue
    fi
    mkdir -p "$dir/$folder" || exit 2
    for f in "$w/$stem.D\$\$" "$w/$stem".DA[1-6] "$w/$stem".TTL "$w/$stem".INS "$w/$stem".VOC; do
      [ -f "$f" ] && cp "$f" "$dir/$folder/"
    done
    printf 'built    %s\n' "$folder"
    continue
  fi
  case "$kind" in
    big) tool=agtbig.zip exe=COMPILEB.EXE ;;
    *)   tool=agt135.zip exe=COMPILE.EXE ;;
  esac
  if ! a=$(download "$src/$zip") || ! t=$(download "$tools/$tool"); then
    printf 'FAILED   %s: download failed\n' "$folder"; continue
  fi
  unzip -qqo "$a" -d "$w/in" < /dev/null
  unzip -p "$t" "$exe" > "$w/$exe" < /dev/null
  for e in DAT CMD MSG TTL INS; do            # DOS wants upper-case 8.3 names
    f=$(find "$w/in" -type f -iname "$stem.$e" | head -n 1)
    [ -n "$f" ] && cp "$f" "$w/$stem.$e"
  done
  rm -rf "$w/in"
  # Two Ways spells its header line "RESURRECTION ROOM 3".  The DOS compilers
  # only know RESURRECTION_ROOM and skip the line without a word, which would
  # resurrect the player in the starting room; the author's own solution
  # (TWOWAYS.SOL) has every resurrection land in room 3.  Water has the same
  # spelling, but names its starting room, which is the default anyway.
  if LC_ALL=C grep -q '^RESURRECTION ROOM ' "$w/$stem.DAT"; then
    LC_ALL=C sed 's/^RESURRECTION ROOM /RESURRECTION_ROOM /' "$w/$stem.DAT" > "$w/fixed.dat" &&
      mv "$w/fixed.dat" "$w/$stem.DAT"
  fi
  # Magic Mansion's and The Pyramid's .CMD files are listings made by a
  # decompiler from the compiled games, and it had two faults.  It printed
  # VariableEquals as "VariableGT" (its own comment on the line still says
  # "is equal to"; a real VariableGT says "is greater than"), and in Mansion
  # it ran ChangePassageway's room number into the comment's semicolon
  # ("2   23; Change ..."), which the compiler reads as room 0.  Compiled as
  # they stand, Mansion cannot be won (the book never appears and the safe
  # opens onto nothing) and Pyramid prints its desert messages every turn.
  if [ -f "$w/$stem.CMD" ] &&
     LC_ALL=C grep -q -e 'VariableGT .*; .* is equal to ' -e '^ *ChangePassageway  *[0-9][0-9]*  *[0-9][0-9]*;' "$w/$stem.CMD"; then
    LC_ALL=C sed -e '/; .* is equal to /s/VariableGT /VariableEquals /' \
                 -e 's/^\( *ChangePassageway  *[0-9][0-9]*  *[0-9][0-9]*\);/\1 ;/' \
      "$w/$stem.CMD" > "$w/fixed.cmd" && mv "$w/fixed.cmd" "$w/$stem.CMD"
  fi
  # Fast Lane was written with AGT 1.18, and its homework puzzle hangs on
  # two "COMMAND GO ON" metacommands.  The compilers that survive (1.35, 1.5,
  # 1.7) want a noun after a preposition in a header and drop both without a
  # word, which leaves the game stuck at 35 points.  No 1.18 compiler is to
  # be had, so we take it that 1.18 kept them as verb GO, noun ON: compile
  # them with a stand-in noun here and write ON over it in the .DA5 below.
  goon=
  if [ -f "$w/$stem.CMD" ] && LC_ALL=C grep -q '^COMMAND GO ON' "$w/$stem.CMD" &&
     ! LC_ALL=C grep -q -i '^COMMAND  *\(GO\|LEAVE\|DUMMY_VERB1\)  *DOOR' "$w/$stem.CMD"; then
    LC_ALL=C sed 's/^COMMAND GO ON/COMMAND GO DOOR/' "$w/$stem.CMD" > "$w/fixed.cmd" &&
      mv "$w/fixed.cmd" "$w/$stem.CMD" && goon=1
  fi
  if ! compile "$w" "${exe%.EXE}" "$stem" || [ ! -s "$w/$stem.DA1" ]; then
    printf 'FAILED   %s: the compiler did not finish\n' "$folder"; continue
  fi
  mkdir -p "$dir/$folder" || exit 2
  if [ -n "$goon" ]; then   # header: verb string[22], noun string[22]
    LC_ALL=C perl -0777 -pi -e 's/(\x0bDUMMY_VERB1\x00{11})\x04DOOR/$1\x02ON\x00\x00/g' "$w/$stem.DA5"
  fi
  for f in "$w/$stem.D\$\$" "$w/$stem".DA[1-6]; do
    [ -f "$f" ] && cp "$f" "$dir/$folder/"
  done
  printf 'built    %s\n' "$folder"
done

echo "compile_games.sh: now run 'sh test/fetch_games.sh fetch' to add the .TTL/.INS files and verify"
